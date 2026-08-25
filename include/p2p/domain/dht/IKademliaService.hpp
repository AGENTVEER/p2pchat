#pragma once

// include/p2p/domain/dht/IKademliaService.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"
#include "p2p/domain/peer/PeerRecord.hpp"

namespace p2p {

class IKademliaService {
public:
    virtual ~IKademliaService() noexcept = default;

    [[nodiscard]] virtual Result<void>       joinNetwork(const PeerEndpoint& bootstrap) = 0;
    [[nodiscard]] virtual Result<PeerRecord> findPeer(const PeerId& peerId) = 0;
    [[nodiscard]] virtual Result<void>       storePeer(const PeerRecord& record) = 0;
};

}  // namespace p2p
