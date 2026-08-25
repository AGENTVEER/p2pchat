// src/p2p/application/dht/RoutingTable.cpp

#include "p2p/application/dht/RoutingTable.hpp"

#include <algorithm>

namespace p2p {

RoutingTable::RoutingTable(
    PeerId                                  localNodeId,
    std::shared_ptr<IKBucketEvictionPolicy> evictionPolicy)
    : localNodeId_{std::move(localNodeId)},
      evictionPolicy_{std::move(evictionPolicy)} {
    for (auto& bucket : buckets_) {
        bucket = KBucket{evictionPolicy_};
    }
}

std::size_t RoutingTable::bucketIndex(const PeerId& nodeId) const noexcept {
    auto dist = localNodeId_.xorDistance(nodeId);
    PeerId distId{dist};
    int lz = distId.leadingZeroBits();
    if (lz >= 160) return 0;
    return static_cast<std::size_t>(159 - lz);
}

bool RoutingTable::addContact(const Contact& contact) {
    if (contact.nodeId == localNodeId_) return false;
    std::size_t idx = bucketIndex(contact.nodeId);
    return buckets_[idx].addContact(contact);
}

void RoutingTable::removeContact(const PeerId& nodeId) {
    if (nodeId == localNodeId_) return;
    std::size_t idx = bucketIndex(nodeId);
    buckets_[idx].removeContact(nodeId);
}

void RoutingTable::updateLastSeen(const PeerId& nodeId) {
    if (nodeId == localNodeId_) return;
    std::size_t idx = bucketIndex(nodeId);
    buckets_[idx].updateLastSeen(nodeId);
}

std::vector<Contact> RoutingTable::findClosest(const PeerId& target, std::size_t count) const {
    std::vector<Contact> candidates;
    for (const auto& bucket : buckets_) {
        auto c = bucket.contacts();
        candidates.insert(candidates.end(), c.begin(), c.end());
    }

    std::sort(candidates.begin(), candidates.end(), [&](const Contact& a, const Contact& b) {
        return target.xorDistance(a.nodeId) < target.xorDistance(b.nodeId);
    });

    if (candidates.size() > count) {
        candidates.resize(count);
    }
    return candidates;
}

std::size_t RoutingTable::totalContacts() const {
    std::size_t total = 0;
    for (const auto& b : buckets_) {
        total += b.size();
    }
    return total;
}

}  // namespace p2p
