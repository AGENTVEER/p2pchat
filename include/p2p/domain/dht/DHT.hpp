#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/domain/peer/Peer.hpp"
#include <vector>
#include <array>

namespace p2p::domain {

struct Contact {
    common::PeerId nodeId{};
    std::vector<PeerEndpoint> endpoints{};
    common::Timestamp lastSeen{};
    uint8_t failCount{0};

    [[nodiscard]] constexpr bool operator==(const Contact& other) const noexcept = default;
};

struct DHTRecord {
    common::PeerId key{};
    std::vector<uint8_t> payload{};
    common::Timestamp storedAt{};
    common::Timestamp expiresAt{};
    std::array<uint8_t, 64> publisherSignature{};

    [[nodiscard]] bool isExpired(common::Timestamp now = common::Timestamp::now()) const noexcept {
        return expiresAt.epochMs <= now.epochMs;
    }

    [[nodiscard]] size_t byteSize() const noexcept {
        return key.size() + payload.size() + publisherSignature.size() + sizeof(int64_t) * 2;
    }
};

} // namespace p2p::domain
