#pragma once

#include "p2p/common/types/Types.hpp"
#include <string>
#include <vector>

namespace p2p::domain {

struct PeerEndpoint {
    std::string address;
    uint16_t port{0};
    common::Transport transport{common::Transport::Tcp};

    [[nodiscard]] constexpr bool operator==(const PeerEndpoint& other) const noexcept = default;
};

struct PeerRecord {
    common::PeerId peerId{};
    common::PublicKey publicKey{};
    std::string alias;
    std::vector<PeerEndpoint> endpoints;
    common::Timestamp lastSeen{};
    uint32_t failCount{0};

    [[nodiscard]] constexpr bool operator==(const PeerRecord& other) const noexcept = default;
};

} // namespace p2p::domain
