#pragma once

#include "p2p/domain/identity/Identity.hpp"
#include "p2p/domain/peer/Peer.hpp"
#include "p2p/domain/messaging/Messaging.hpp"
#include "p2p/domain/group/Group.hpp"
#include "p2p/security/SodiumCrypto.hpp"
#include "p2p/persistence/repositories/Repositories.hpp"
#include "p2p/discovery/kademlia/Kademlia.hpp"
#include "p2p/networking/connection/ConnectionManager.hpp"
#include "p2p/application/delivery/Delivery.hpp"
#include "p2p/events/EventBus.hpp"
#include "p2p/common/result/Result.hpp"
#include <memory>

namespace p2p::application {

// 1. IdentityService
class IdentityService : public security::ISigner {
public:
    explicit IdentityService(std::shared_ptr<persistence::IIdentityRepository> repo)
        : repo_(std::move(repo)) {}

    common::Result<void> loadOrCreate() {
        if (repo_->exists()) {
            auto loadRes = repo_->load();
            if (!loadRes.isOk()) return loadRes.error();
            keyPair_ = loadRes.value();
        } else {
            // Generate Ed25519 keypair
            domain::KeyPair kp;
            unsigned char sk[crypto_sign_SECRETKEYBYTES];
            crypto_sign_keypair(kp.identity.publicKey.rawData(), sk);
            std::memcpy(kp.privateKey.data(), sk, 32);

            // Compute PeerId from PublicKey using SHA256 / Blake2b first 20 bytes
            crypto_generichash(kp.identity.peerId.rawData(), 20, kp.identity.publicKey.rawData(), 32, nullptr, 0);

            auto saveRes = repo_->save(kp);
            if (!saveRes.isOk()) return saveRes.error();
            keyPair_ = kp;
        }
        signer_ = std::make_unique<security::SodiumSigner>(keyPair_);
        return common::Result<void>::ok();
    }

    std::array<uint8_t, 64> sign(std::span<const uint8_t> data) override {
        return signer_->sign(data);
    }

    bool verify(std::span<const uint8_t> data, std::span<const uint8_t, 64> sig, const common::PublicKey& pubKey) override {
        return signer_->verify(data, sig, pubKey);
    }

    [[nodiscard]] domain::NodeIdentity getIdentity() const noexcept {
        return keyPair_.identity;
    }

private:
    std::shared_ptr<persistence::IIdentityRepository> repo_;
    domain::KeyPair keyPair_;
    std::unique_ptr<security::SodiumSigner> signer_;
};

// 2. ProfileService
class ProfileService {
public:
    explicit ProfileService(std::shared_ptr<persistence::IProfileRepository> repo) : repo_(std::move(repo)) {}

    common::Result<void> loadOrCreate() {
        if (repo_->exists()) {
            auto loadRes = repo_->load();
            if (!loadRes.isOk()) return loadRes.error();
            profile_ = loadRes.value();
        } else {
            profile_.alias = "AnonymousPeer";
            repo_->save(profile_);
        }
        return common::Result<void>::ok();
    }

    common::Result<void> updateAlias(std::string alias) {
        profile_.alias = std::move(alias);
        return repo_->save(profile_);
    }

    [[nodiscard]] domain::IdentityProfile getProfile() const noexcept {
        return profile_;
    }

private:
    std::shared_ptr<persistence::IProfileRepository> repo_;
    domain::IdentityProfile profile_;
};

// 3. PeerManager
class PeerManager {
public:
    PeerManager(std::shared_ptr<persistence::IPeerRepository> peerRepo,
                std::shared_ptr<discovery::IPeerDiscovery> discovery,
                std::shared_ptr<networking::ConnectionManager> connectionManager)
        : peerRepo_(std::move(peerRepo)),
          discovery_(std::move(discovery)),
          connectionManager_(std::move(connectionManager)) {}

    common::Result<domain::PeerRecord> lookupPeer(const common::PeerId& peerId) {
        auto dbRes = peerRepo_->getById(peerId);
        if (dbRes.isOk()) return dbRes.value();
        return discoverPeer(peerId);
    }

    common::Result<domain::PeerRecord> discoverPeer(const common::PeerId& peerId) {
        auto discRes = discovery_->findPeer(peerId);
        if (discRes.isOk()) {
            peerRepo_->save(discRes.value());
            return discRes.value();
        }
        return discRes.error();
    }

    common::Result<void> connectToPeer(const common::PeerId& peerId) {
        auto peerRes = lookupPeer(peerId);
        if (!peerRes.isOk()) return peerRes.error();
        return connectionManager_->connect(peerId, peerRes.value().endpoints);
    }

    void disconnectPeer(const common::PeerId& peerId) {
        connectionManager_->disconnect(peerId);
    }

    [[nodiscard]] bool isOnline(const common::PeerId& peerId) const {
        return connectionManager_->isConnected(peerId);
    }

    [[nodiscard]] std::vector<domain::PeerRecord> knownPeers() const {
        auto res = peerRepo_->listAll();
        return res.isOk() ? res.value() : std::vector<domain::PeerRecord>{};
    }

private:
    std::shared_ptr<persistence::IPeerRepository> peerRepo_;
    std::shared_ptr<discovery::IPeerDiscovery> discovery_;
    std::shared_ptr<networking::ConnectionManager> connectionManager_;
};

// 4. MessagingService
class IMessagingService {
public:
    virtual ~IMessagingService() = default;
    virtual common::Result<common::MessageId> sendMessage(const common::PeerId& peerId, std::string text) = 0;
    virtual void handleMessage(const domain::MessageEnvelope& envelope) = 0;
    virtual void handleTyping(const common::ConversationId& convId, const common::PeerId& peerId, bool isTyping) = 0;
};

class MessagingService : public IMessagingService {
public:
    MessagingService(std::shared_ptr<persistence::IMessageRepository> messageRepo,
                     std::shared_ptr<persistence::IConversationRepository> conversationRepo,
                     std::shared_ptr<IDeliveryManager> deliveryManager,
                     std::shared_ptr<events::EventBus> eventBus,
                     common::PeerId selfPeerId)
        : messageRepo_(std::move(messageRepo)),
          conversationRepo_(std::move(conversationRepo)),
          deliveryManager_(std::move(deliveryManager)),
          eventBus_(std::move(eventBus)),
          selfPeerId_(selfPeerId) {}

    common::Result<common::MessageId> sendMessage(const common::PeerId& peerId, std::string text) override {
        // Find or create conversation
        auto convRes = conversationRepo_->findByParticipants({selfPeerId_, peerId});
        domain::Conversation conv;
        if (convRes.isOk()) {
            conv = convRes.value();
        } else {
            randombytes_buf(conv.conversationId.rawData(), 16);
            conv.participants = {selfPeerId_, peerId};
            conv.createdAt = common::Timestamp::now();
            conversationRepo_->save(conv);
        }

        common::MessageId msgId;
        randombytes_buf(msgId.rawData(), 16);

        domain::Message msg;
        msg.messageId = msgId;
        msg.conversationId = conv.conversationId;
        msg.sender = selfPeerId_;
        msg.content.text = std::move(text);
        msg.timestamp = common::Timestamp::now();

        messageRepo_->save(msg);

        // Build envelope
        domain::MessageEnvelope envelope;
        envelope.messageId = msgId;
        envelope.sender = selfPeerId_;
        envelope.conversationId = conv.conversationId;
        envelope.type = common::MessageType::Chat;
        envelope.timestamp = msg.timestamp;
        envelope.payload.assign(msg.content.text.begin(), msg.content.text.end());

        deliveryManager_->deliver(envelope, {peerId});
        return msgId;
    }

    void handleMessage(const domain::MessageEnvelope& envelope) override {
        domain::Message msg;
        msg.messageId = envelope.messageId;
        msg.conversationId = envelope.conversationId;
        msg.sender = envelope.sender;
        msg.content.text = std::string(envelope.payload.begin(), envelope.payload.end());
        msg.timestamp = envelope.timestamp;

        messageRepo_->save(msg);
        eventBus_->publish(events::MessageReceivedEvent{msg, common::Timestamp::now()});
    }

    void handleTyping(const common::ConversationId& /*convId*/, const common::PeerId& /*peerId*/, bool /*isTyping*/) override {}

private:
    std::shared_ptr<persistence::IMessageRepository> messageRepo_;
    std::shared_ptr<persistence::IConversationRepository> conversationRepo_;
    std::shared_ptr<IDeliveryManager> deliveryManager_;
    std::shared_ptr<events::EventBus> eventBus_;
    common::PeerId selfPeerId_;
};

// 5. GroupKeyManager & GroupService
class GroupKeyManager {
public:
    explicit GroupKeyManager(std::shared_ptr<persistence::IGroupKeyRepository> keyRepo) : keyRepo_(std::move(keyRepo)) {}

    common::Result<domain::GroupKey> create(const common::GroupId& groupId) {
        domain::GroupKey key;
        key.groupId = groupId;
        key.version = 1;
        key.createdAt = common::Timestamp::now();
        randombytes_buf(key.keyBytes.data(), 32);

        auto saveRes = keyRepo_->save(key);
        if (!saveRes.isOk()) return saveRes.error();
        return key;
    }

    common::Result<domain::GroupKey> current(const common::GroupId& groupId) {
        return keyRepo_->getLatest(groupId);
    }

    common::Result<std::vector<uint8_t>> encryptPayload(const common::GroupId& groupId, std::span<const uint8_t> payload) {
        auto keyRes = current(groupId);
        if (!keyRes.isOk()) return keyRes.error();

        security::SodiumAeadCryptoProvider crypto;
        std::array<uint8_t, 12> nonce{};
        randombytes_buf(nonce.data(), 12);

        auto enc = crypto.encrypt(keyRes.value().keyBytes, nonce, payload, {});
        // Output format: [12B nonce][16B authTag][ciphertext]
        std::vector<uint8_t> out(12 + 16 + enc.ciphertext.size());
        std::memcpy(out.data(), enc.nonce.data(), 12);
        std::memcpy(out.data() + 12, enc.authTag.data(), 16);
        std::memcpy(out.data() + 28, enc.ciphertext.data(), enc.ciphertext.size());
        return out;
    }

    common::Result<std::vector<uint8_t>> decryptPayload(const common::GroupId& groupId, std::span<const uint8_t> ciphertext) {
        if (ciphertext.size() < 28) return common::Error(common::ErrorCode::CryptoError, "Ciphertext too short");
        auto keyRes = current(groupId);
        if (!keyRes.isOk()) return keyRes.error();

        security::SodiumAeadCryptoProvider crypto;
        std::array<uint8_t, 12> nonce{};
        std::array<uint8_t, 16> authTag{};
        std::memcpy(nonce.data(), ciphertext.data(), 12);
        std::memcpy(authTag.data(), ciphertext.data() + 12, 16);

        std::span<const uint8_t> dataSpan(ciphertext.data() + 28, ciphertext.size() - 28);
        return crypto.decrypt(keyRes.value().keyBytes, nonce, dataSpan, authTag, {});
    }

private:
    std::shared_ptr<persistence::IGroupKeyRepository> keyRepo_;
};

class IGroupService {
public:
    virtual ~IGroupService() = default;
    virtual common::Result<common::GroupId> createGroup(std::string name, const std::vector<common::PeerId>& members) = 0;
    virtual common::Result<common::MessageId> sendMessage(const common::GroupId& groupId, std::string text) = 0;
    virtual common::Result<void> addMember(const common::GroupId& groupId, const common::PeerId& peerId) = 0;
    virtual common::Result<void> removeMember(const common::GroupId& groupId, const common::PeerId& peerId) = 0;
};

class GroupService : public IGroupService {
public:
    GroupService(std::shared_ptr<persistence::IGroupRepository> groupRepo,
                 std::shared_ptr<GroupKeyManager> keyManager,
                 std::shared_ptr<IDeliveryManager> deliveryManager,
                 std::shared_ptr<IMessagingService> messagingService,
                 std::shared_ptr<events::EventBus> eventBus,
                 common::PeerId selfPeerId)
        : groupRepo_(std::move(groupRepo)),
          keyManager_(std::move(keyManager)),
          deliveryManager_(std::move(deliveryManager)),
          messagingService_(std::move(messagingService)),
          eventBus_(std::move(eventBus)),
          selfPeerId_(selfPeerId) {}

    common::Result<common::GroupId> createGroup(std::string name, const std::vector<common::PeerId>& members) override {
        common::GroupId gid;
        randombytes_buf(gid.rawData(), 16);

        domain::Group grp;
        grp.groupId = gid;
        grp.name = std::move(name);
        grp.owner = selfPeerId_;
        grp.keyVersion = 1;

        groupRepo_->save(grp);
        keyManager_->create(gid);

        // Add self as owner
        domain::GroupMember selfMember;
        selfMember.peerId = selfPeerId_;
        selfMember.role = common::GroupRole::Owner;
        selfMember.joinedAt = common::Timestamp::now();
        groupRepo_->addMember(gid, selfMember);

        // Add other members
        for (const auto& peer : members) {
            domain::GroupMember m;
            m.peerId = peer;
            m.role = common::GroupRole::Member;
            m.joinedAt = common::Timestamp::now();
            groupRepo_->addMember(gid, m);
        }

        return gid;
    }

    common::Result<common::MessageId> sendMessage(const common::GroupId& groupId, std::string text) override {
        auto membersRes = groupRepo_->listMembers(groupId);
        if (!membersRes.isOk()) return membersRes.error();

        std::vector<common::PeerId> targets;
        for (const auto& m : membersRes.value()) {
            if (m.peerId != selfPeerId_) {
                targets.push_back(m.peerId);
            }
        }

        // Encrypt with group key
        std::span<const uint8_t> plainSpan(reinterpret_cast<const uint8_t*>(text.data()), text.size());
        auto encRes = keyManager_->encryptPayload(groupId, plainSpan);
        if (!encRes.isOk()) return encRes.error();

        common::MessageId msgId;
        randombytes_buf(msgId.rawData(), 16);

        domain::MessageEnvelope env;
        env.messageId = msgId;
        env.sender = selfPeerId_;
        std::memcpy(env.conversationId.rawData(), groupId.rawData(), 16);
        env.type = common::MessageType::Group;
        env.timestamp = common::Timestamp::now();
        env.payload = std::move(encRes.value());

        deliveryManager_->deliver(env, targets);
        return msgId;
    }

    common::Result<void> addMember(const common::GroupId& groupId, const common::PeerId& peerId) override {
        domain::GroupMember m;
        m.peerId = peerId;
        m.role = common::GroupRole::Member;
        m.joinedAt = common::Timestamp::now();
        return groupRepo_->addMember(groupId, m);
    }

    common::Result<void> removeMember(const common::GroupId& groupId, const common::PeerId& peerId) override {
        return groupRepo_->removeMember(groupId, peerId);
    }

private:
    std::shared_ptr<persistence::IGroupRepository> groupRepo_;
    std::shared_ptr<GroupKeyManager> keyManager_;
    std::shared_ptr<IDeliveryManager> deliveryManager_;
    std::shared_ptr<IMessagingService> messagingService_;
    std::shared_ptr<events::EventBus> eventBus_;
    common::PeerId selfPeerId_;
};

} // namespace p2p::application
