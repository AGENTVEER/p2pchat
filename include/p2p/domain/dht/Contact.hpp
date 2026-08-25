#pragma once

// include/p2p/domain/dht/Contact.hpp

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"

#include <cstdint>
#include <vector>

namespace p2p {

/// A DHT contact node in the routing table.
struct Contact {
    PeerId                   nodeId;
    std::vector<PeerEndpoint> endpoints;
    Timestamp                lastSeen{Timestamp::now()};
    std::uint8_t             failCount{0};

    Contact() noexcept = default;
    Contact(PeerId id, std::vector<PeerEndpoint> eps, Timestamp ls = Timestamp::now(), std::uint8_t fc = 0) noexcept
        : nodeId{std::move(id)}, endpoints{std::move(eps)}, lastSeen{ls}, failCount{fc} {}

    bool operator==(const Contact& o) const noexcept {
        return nodeId == o.nodeId;
    }
};

}  // namespace p2p
