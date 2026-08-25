#pragma once

// include/p2p/domain/dht/DHTRecord.hpp

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"

#include <cstddef>
#include <vector>

namespace p2p {

/// A signed key-value record stored in the DHT overlay network.
struct DHTRecord {
    PeerId                 key;
    std::vector<std::byte> payload;
    Timestamp              storedAt{Timestamp::now()};
    Timestamp              expiresAt{Timestamp::now()};
    std::vector<std::byte> publisherSignature; // 64 bytes Ed25519 signature

    DHTRecord() noexcept = default;

    [[nodiscard]] bool isExpired(Timestamp now = Timestamp::now()) const noexcept {
        return expiresAt.epochMs > 0 && expiresAt.epochMs <= now.epochMs;
    }

    bool operator==(const DHTRecord& o) const noexcept {
        return key == o.key;
    }
};

}  // namespace p2p
