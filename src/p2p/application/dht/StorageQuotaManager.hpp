#pragma once

// src/p2p/application/dht/StorageQuotaManager.hpp

#include "p2p/common/valueobjects/PeerId.hpp"

#include <cstdint>
#include <map>
#include <mutex>

namespace p2p {

class StorageQuotaManager {
public:
    explicit StorageQuotaManager(std::uint64_t maxBytesPerPeer = 10 * 1024 * 1024) noexcept
        : maxBytesPerPeer_{maxBytesPerPeer} {}

    [[nodiscard]] bool checkQuota(const PeerId& peerId, std::uint64_t additionalBytes) const;
    void               addUsage(const PeerId& peerId, std::uint64_t bytes);
    void               removeUsage(const PeerId& peerId, std::uint64_t bytes);

private:
    std::uint64_t                maxBytesPerPeer_{10 * 1024 * 1024}; // 10 MiB per peer
    mutable std::mutex           mutex_;
    std::map<PeerId, std::uint64_t> usage_;
};

}  // namespace p2p
