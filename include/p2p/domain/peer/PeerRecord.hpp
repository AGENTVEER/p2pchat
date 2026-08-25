#pragma once

// include/p2p/domain/peer/PeerRecord.hpp

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/PublicKey.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"

#include <string>
#include <vector>

namespace p2p {

/// Known peer record persisted in the peer store.
struct PeerRecord {
    PeerId                   peerId;
    PublicKey                publicKey;
    std::string              alias;
    std::vector<PeerEndpoint> endpoints;
    Timestamp                lastSeen;
    std::int32_t             failCount{0};

    PeerRecord() noexcept = default;

    bool operator==(const PeerRecord& o) const noexcept {
        return peerId == o.peerId;
    }
};

}  // namespace p2p
