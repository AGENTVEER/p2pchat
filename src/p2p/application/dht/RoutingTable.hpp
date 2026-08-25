#pragma once

// src/p2p/application/dht/RoutingTable.hpp

#include "p2p/application/dht/KBucket.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"

#include <array>
#include <memory>
#include <vector>

namespace p2p {

/// 160-bucket Kademlia routing table.
class RoutingTable {
public:
    static constexpr std::size_t NUM_BUCKETS = 160; // 160 bits for 20-byte PeerId

    explicit RoutingTable(
        PeerId                                  localNodeId,
        std::shared_ptr<IKBucketEvictionPolicy> evictionPolicy = nullptr);

    bool addContact(const Contact& contact);
    void removeContact(const PeerId& nodeId);
    void updateLastSeen(const PeerId& nodeId);
    [[nodiscard]] std::vector<Contact> findClosest(const PeerId& target, std::size_t count = 20) const;
    [[nodiscard]] std::size_t totalContacts() const;

private:
    PeerId                                  localNodeId_;
    std::array<KBucket, NUM_BUCKETS>        buckets_;
    std::shared_ptr<IKBucketEvictionPolicy> evictionPolicy_;

    [[nodiscard]] std::size_t bucketIndex(const PeerId& nodeId) const noexcept;
};

}  // namespace p2p
