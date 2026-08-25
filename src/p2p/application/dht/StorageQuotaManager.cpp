// src/p2p/application/dht/StorageQuotaManager.cpp

#include "p2p/application/dht/StorageQuotaManager.hpp"

namespace p2p {

bool StorageQuotaManager::checkQuota(const PeerId& peerId, std::uint64_t additionalBytes) const {
    std::lock_guard lock(mutex_);
    auto it = usage_.find(peerId);
    std::uint64_t cur = (it != usage_.end()) ? it->second : 0;
    return (cur + additionalBytes) <= maxBytesPerPeer_;
}

void StorageQuotaManager::addUsage(const PeerId& peerId, std::uint64_t bytes) {
    std::lock_guard lock(mutex_);
    usage_[peerId] += bytes;
}

void StorageQuotaManager::removeUsage(const PeerId& peerId, std::uint64_t bytes) {
    std::lock_guard lock(mutex_);
    auto it = usage_.find(peerId);
    if (it != usage_.end()) {
        if (it->second <= bytes) it->second = 0;
        else it->second -= bytes;
    }
}

}  // namespace p2p
