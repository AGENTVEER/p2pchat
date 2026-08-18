#pragma once

#include "p2p/domain/identity/Identity.hpp"
#include "p2p/domain/peer/Peer.hpp"
#include "p2p/domain/messaging/Messaging.hpp"
#include "p2p/domain/delivery/Delivery.hpp"
#include "p2p/domain/group/Group.hpp"
#include "p2p/domain/file_transfer/FileTransfer.hpp"
#include "p2p/common/result/Result.hpp"
#include <vector>
#include <optional>

namespace p2p::persistence {

class IIdentityRepository {
public:
    virtual ~IIdentityRepository() = default;
    virtual common::Result<void> save(const domain::KeyPair& keys) = 0;
    virtual common::Result<domain::KeyPair> load() = 0;
    virtual bool exists() = 0;
};

class IProfileRepository {
public:
    virtual ~IProfileRepository() = default;
    virtual common::Result<void> save(const domain::IdentityProfile& profile) = 0;
    virtual common::Result<domain::IdentityProfile> load() = 0;
    virtual bool exists() = 0;
};

class IPeerRepository {
public:
    virtual ~IPeerRepository() = default;
    virtual common::Result<void> save(const domain::PeerRecord& rec) = 0;
    virtual common::Result<domain::PeerRecord> getById(const common::PeerId& id) = 0;
    virtual common::Result<std::vector<domain::PeerRecord>> listAll() = 0;
    virtual common::Result<void> deleteById(const common::PeerId& id) = 0;
    virtual common::Result<void> incrementFailCount(const common::PeerId& id) = 0;
    virtual common::Result<void> resetFailCount(const common::PeerId& id) = 0;
    virtual common::Result<int> deleteStale(int64_t olderThanMs) = 0;
};

class IMessageRepository {
public:
    virtual ~IMessageRepository() = default;
    virtual common::Result<void> save(const domain::Message& msg) = 0;
    virtual common::Result<domain::Message> getById(const common::MessageId& id) = 0;
    virtual common::Result<std::vector<domain::Message>> listByConversation(
        const common::ConversationId& convId, int limit, int offset) = 0;
    virtual common::Result<void> updateStatus(
        const common::MessageId& msgId, const common::PeerId& peerId, common::DeliveryState status) = 0;
    virtual common::Result<int> deleteExpired(int64_t beforeMs) = 0;
};

class IConversationRepository {
public:
    virtual ~IConversationRepository() = default;
    virtual common::Result<void> save(const domain::Conversation& conv) = 0;
    virtual common::Result<domain::Conversation> getById(const common::ConversationId& id) = 0;
    virtual common::Result<domain::Conversation> findByParticipants(const std::vector<common::PeerId>& peers) = 0;
    virtual common::Result<std::vector<domain::Conversation>> listAll() = 0;
};

class IGroupRepository {
public:
    virtual ~IGroupRepository() = default;
    virtual common::Result<void> save(const domain::Group& grp) = 0;
    virtual common::Result<domain::Group> getById(const common::GroupId& id) = 0;
    virtual common::Result<void> addMember(const common::GroupId& groupId, const domain::GroupMember& member) = 0;
    virtual common::Result<void> removeMember(const common::GroupId& groupId, const common::PeerId& peerId) = 0;
    virtual common::Result<std::vector<domain::GroupMember>> listMembers(const common::GroupId& groupId) = 0;
    virtual common::Result<void> updateKeyVersion(const common::GroupId& groupId, int version) = 0;
};

class IGroupKeyRepository {
public:
    virtual ~IGroupKeyRepository() = default;
    virtual common::Result<void> save(const domain::GroupKey& key) = 0;
    virtual common::Result<domain::GroupKey> getLatest(const common::GroupId& groupId) = 0;
    virtual common::Result<std::vector<domain::GroupKey>> listVersions(const common::GroupId& groupId) = 0;
};

class IFileTransferRepository {
public:
    virtual ~IFileTransferRepository() = default;
    virtual common::Result<void> save(const domain::FileTransfer& rec) = 0;
    virtual common::Result<domain::FileTransfer> getById(const common::TransferId& id) = 0;
    virtual common::Result<void> updateBitfield(const common::TransferId& id, const common::ChunkBitfield& bitfield) = 0;
    virtual common::Result<void> updateStatus(const common::TransferId& id, common::TransferStatus status) = 0;
    virtual common::Result<std::vector<domain::FileTransfer>> listIncomplete() = 0;
};

class IOfflineMessageStore {
public:
    virtual ~IOfflineMessageStore() = default;
    virtual common::Result<void> store(const domain::MessageEnvelope& envelope, const common::PeerId& targetPeer) = 0;
    virtual common::Result<std::vector<domain::MessageEnvelope>> retrieve(const common::PeerId& peerId) = 0;
    virtual common::Result<void> deleteForPeer(const common::PeerId& peerId) = 0;
    virtual common::Result<int> deleteExpired(int64_t nowMs) = 0;
};

} // namespace p2p::persistence
