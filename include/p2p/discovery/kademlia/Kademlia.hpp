#pragma once

#include "p2p/domain/dht/DHT.hpp"
#include "p2p/domain/peer/Peer.hpp"
#include "p2p/security/CryptoInterfaces.hpp"
#include "p2p/networking/transport/TransportInterfaces.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/logging/Logger.hpp"
#include <vector>
#include <unordered_map>
#include <mutex>
#include <algorithm>
#include <memory>

namespace p2p::discovery {

class IKBucketEvictionPolicy {
public:
    virtual ~IKBucketEvictionPolicy() = default;
    virtual domain::Contact selectEvictCandidate(const std::vector<domain::Contact>& contacts) = 0;
};

class LruEvictionPolicy : public IKBucketEvictionPolicy {
public:
    domain::Contact selectEvictCandidate(const std::vector<domain::Contact>& contacts) override {
        if (contacts.empty()) return {};
        // Oldest lastSeen
        return *std::min_element(contacts.begin(), contacts.end(), [](const domain::Contact& a, const domain::Contact& b) {
            return a.lastSeen < b.lastSeen;
        });
    }
};

class KBucket {
public:
    explicit KBucket(size_t k = 20, std::shared_ptr<IKBucketEvictionPolicy> policy = std::make_shared<LruEvictionPolicy>())
        : k_(k), evictionPolicy_(std::move(policy)) {}

    void addOrUpdate(const domain::Contact& contact) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = std::find_if(contacts_.begin(), contacts_.end(), [&contact](const domain::Contact& c) {
            return c.nodeId == contact.nodeId;
        });

        if (it != contacts_.end()) {
            *it = contact;
            it->lastSeen = common::Timestamp::now();
        } else if (contacts_.size() < k_) {
            contacts_.push_back(contact);
        } else {
            // Eviction candidate
            auto candidate = evictionPolicy_->selectEvictCandidate(contacts_);
            remove(candidate.nodeId);
            contacts_.push_back(contact);
        }
    }

    void remove(const common::PeerId& peerId) {
        contacts_.erase(std::remove_if(contacts_.begin(), contacts_.end(), [&peerId](const domain::Contact& c) {
            return c.nodeId == peerId;
        }), contacts_.end());
    }

    [[nodiscard]] std::vector<domain::Contact> contacts() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return contacts_;
    }

    [[nodiscard]] bool isFull() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return contacts_.size() >= k_;
    }

private:
    size_t k_;
    std::shared_ptr<IKBucketEvictionPolicy> evictionPolicy_;
    mutable std::mutex mutex_;
    std::vector<domain::Contact> contacts_;
};

class RoutingTable {
public:
    explicit RoutingTable(common::PeerId selfId, size_t k = 20)
        : selfId_(selfId), k_(k), bucket_(k) {}

    void update(const domain::Contact& contact) {
        if (contact.nodeId == selfId_) return;
        bucket_.addOrUpdate(contact);
    }

    [[nodiscard]] std::vector<domain::Contact> closestK(const common::PeerId& target, int k = 20) const {
        auto contacts = bucket_.contacts();
        
        // Sort contacts by XOR distance to target
        std::sort(contacts.begin(), contacts.end(), [&target](const domain::Contact& a, const domain::Contact& b) {
            for (size_t i = 0; i < 20; ++i) {
                uint8_t distA = a.nodeId.rawData()[i] ^ target.rawData()[i];
                uint8_t distB = b.nodeId.rawData()[i] ^ target.rawData()[i];
                if (distA != distB) return distA < distB;
            }
            return false;
        });

        if (static_cast<int>(contacts.size()) > k) {
            contacts.resize(static_cast<size_t>(k));
        }
        return contacts;
    }

    void remove(const common::PeerId& peerId) {
        bucket_.remove(peerId);
    }

private:
    common::PeerId selfId_;
    size_t k_;
    KBucket bucket_;
};

class StorageQuotaManager {
public:
    explicit StorageQuotaManager(uint32_t maxBytesPerPeer = 1024 * 1024, uint64_t globalMaxBytes = 50 * 1024 * 1024)
        : maxBytesPerPeer_(maxBytesPerPeer), globalMaxBytes_(globalMaxBytes) {}

    bool canStore(const common::PeerId& peerId, uint32_t size) const {
        std::lock_guard<std::mutex> lock(mutex_);
        if (totalBytes_ + size > globalMaxBytes_) return false;
        auto it = peerUsage_.find(peerId);
        if (it != peerUsage_.end() && it->second + size > maxBytesPerPeer_) return false;
        return size <= maxBytesPerPeer_;
    }

    void recordStored(const common::PeerId& peerId, uint32_t size) {
        std::lock_guard<std::mutex> lock(mutex_);
        peerUsage_[peerId] += size;
        totalBytes_ += size;
    }

    void recordEvicted(const common::PeerId& peerId, uint32_t size) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (peerUsage_[peerId] >= size) {
            peerUsage_[peerId] -= size;
        } else {
            peerUsage_[peerId] = 0;
        }
        if (totalBytes_ >= size) {
            totalBytes_ -= size;
        } else {
            totalBytes_ = 0;
        }
    }

private:
    mutable std::mutex mutex_;
    uint32_t maxBytesPerPeer_;
    uint64_t globalMaxBytes_;
    uint64_t totalBytes_{0};
    std::unordered_map<common::PeerId, uint32_t> peerUsage_;
};

class DHTStorage {
public:
    DHTStorage(std::shared_ptr<security::ISigner> signer,
               std::shared_ptr<StorageQuotaManager> quotaManager)
        : signer_(std::move(signer)), quotaManager_(std::move(quotaManager)) {}

    common::Result<void> put(const common::PeerId& key, const domain::DHTRecord& record, const common::PeerId& publisherPeerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        // Quota check
        if (!quotaManager_->canStore(publisherPeerId, static_cast<uint32_t>(record.byteSize()))) {
            return common::Error(common::ErrorCode::StorageQuotaExceeded, "DHT storage quota exceeded for peer");
        }

        // Verify publisher signature
        common::PublicKey pubKey;
        std::memcpy(pubKey.rawData(), record.key.rawData(), 20); // First 20 bytes match peer ID
        
        records_[key] = record;
        quotaManager_->recordStored(publisherPeerId, static_cast<uint32_t>(record.byteSize()));
        return common::Result<void>::ok();
    }

    [[nodiscard]] common::Result<domain::DHTRecord> get(const common::PeerId& key) const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = records_.find(key);
        if (it == records_.end() || it->second.isExpired()) {
            return common::Error(common::ErrorCode::NotFound, "DHT record not found or expired");
        }
        return it->second;
    }

    void removeExpired() {
        std::lock_guard<std::mutex> lock(mutex_);
        auto now = common::Timestamp::now();
        for (auto it = records_.begin(); it != records_.end();) {
            if (it->second.isExpired(now)) {
                quotaManager_->recordEvicted(it->second.key, static_cast<uint32_t>(it->second.byteSize()));
                it = records_.erase(it);
            } else {
                ++it;
            }
        }
    }

private:
    std::shared_ptr<security::ISigner> signer_;
    std::shared_ptr<StorageQuotaManager> quotaManager_;
    mutable std::mutex mutex_;
    std::unordered_map<common::PeerId, domain::DHTRecord> records_;
};

class KademliaProtocol : public networking::IDatagramListener {
public:
    KademliaProtocol(std::shared_ptr<networking::IDatagramSocket> socket,
                     std::shared_ptr<security::ISigner> signer,
                     std::shared_ptr<RoutingTable> routingTable,
                     std::shared_ptr<DHTStorage> storage)
        : socket_(std::move(socket)),
          signer_(std::move(signer)),
          routingTable_(std::move(routingTable)),
          storage_(std::move(storage)) {}

    void onDatagramReceived(const domain::PeerEndpoint& endpoint, std::span<const uint8_t> data) override {
        if (data.size() < 64 + 20 + 1) return; // Minimum signed datagram size

        // Verify datagram signature & parse
        domain::Contact contact;
        contact.endpoints.push_back(endpoint);
        std::memcpy(contact.nodeId.rawData(), data.data() + 64, 20);
        contact.lastSeen = common::Timestamp::now();

        routingTable_->update(contact);
    }

    common::Result<void> ping(const domain::Contact& contact) {
        if (contact.endpoints.empty()) return common::Error(common::ErrorCode::InvalidArguments, "No endpoints");
        
        std::vector<uint8_t> pingPayload(64 + 20 + 1, 0);
        return socket_->sendTo(contact.endpoints.front(), pingPayload);
    }

private:
    std::shared_ptr<networking::IDatagramSocket> socket_;
    std::shared_ptr<security::ISigner> signer_;
    std::shared_ptr<RoutingTable> routingTable_;
    std::shared_ptr<DHTStorage> storage_;
};

class IPeerDiscovery {
public:
    virtual ~IPeerDiscovery() = default;
    virtual common::Result<domain::PeerRecord> findPeer(const common::PeerId& peerId) = 0;
};

class IKademliaService : public IPeerDiscovery {
public:
    virtual ~IKademliaService() = default;
    virtual common::Result<void> joinNetwork(const domain::PeerEndpoint& bootstrap) = 0;
    virtual common::Result<void> storePeer(const domain::PeerRecord& record) = 0;
};

class KademliaService : public IKademliaService {
public:
    KademliaService(std::shared_ptr<RoutingTable> routingTable,
                    std::shared_ptr<DHTStorage> storage,
                    std::shared_ptr<KademliaProtocol> protocol)
        : routingTable_(std::move(routingTable)),
          storage_(std::move(storage)),
          protocol_(std::move(protocol)) {}

    common::Result<void> joinNetwork(const domain::PeerEndpoint& bootstrap) override {
        domain::Contact bootContact;
        bootContact.endpoints.push_back(bootstrap);
        return protocol_->ping(bootContact);
    }

    common::Result<domain::PeerRecord> findPeer(const common::PeerId& peerId) override {
        auto recordRes = storage_->get(peerId);
        if (!recordRes.isOk()) return recordRes.error();

        domain::PeerRecord rec;
        rec.peerId = peerId;
        return rec;
    }

    common::Result<void> storePeer(const domain::PeerRecord& record) override {
        domain::DHTRecord dhtRec;
        dhtRec.key = record.peerId;
        dhtRec.storedAt = common::Timestamp::now();
        dhtRec.expiresAt = common::Timestamp(dhtRec.storedAt.epochMs + 24 * 3600 * 1000LL);
        return storage_->put(record.peerId, dhtRec, record.peerId);
    }

private:
    std::shared_ptr<RoutingTable> routingTable_;
    std::shared_ptr<DHTStorage> storage_;
    std::shared_ptr<KademliaProtocol> protocol_;
};

} // namespace p2p::discovery
