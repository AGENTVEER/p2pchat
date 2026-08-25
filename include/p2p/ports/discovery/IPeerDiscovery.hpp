#pragma once

// include/p2p/ports/discovery/IPeerDiscovery.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/peer/PeerRecord.hpp"

namespace p2p {

/// Port interface for peer discovery (delegates to KademliaService / mDNS).
class IPeerDiscovery {
public:
    virtual ~IPeerDiscovery() noexcept = default;

    [[nodiscard]] virtual Result<PeerRecord> findPeer(const PeerId& peerId) = 0;
};

}  // namespace p2p
