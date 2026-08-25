#pragma once

// include/p2p/domain/peer/PeerEndpoint.hpp

#include <cstdint>
#include <string>

namespace p2p {

enum class Transport : std::uint8_t {
    TCP  = 0,
    UDP  = 1,
    QUIC = 2,
};

/// A network endpoint at which a peer can be reached.
struct PeerEndpoint {
    std::string address;
    std::uint16_t port{0};
    Transport transport{Transport::TCP};

    PeerEndpoint() noexcept = default;
    PeerEndpoint(std::string addr, std::uint16_t p, Transport t) noexcept
        : address{std::move(addr)}, port{p}, transport{t} {}

    bool operator==(const PeerEndpoint&) const noexcept = default;
};

}  // namespace p2p
