#pragma once

// src/p2p/application/peer/PeerManager.hpp

#include "p2p/application/events/EventBus.hpp"
#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/peer/PeerRecord.hpp"
#include "p2p/ports/discovery/IPeerDiscovery.hpp"
#include "p2p/ports/persistence/IPeerRepository.hpp"

#include <memory>
#include <vector>

namespace p2p {

class PeerManager {
public:
    PeerManager(
        std::shared_ptr<IPeerRepository> repo,
        std::shared_ptr<IPeerDiscovery>  discovery,
        std::shared_ptr<EventBus>        eventBus = nullptr) noexcept;

    [[nodiscard]] Result<void>                   addPeer(const PeerRecord& peer);
    [[nodiscard]] Result<PeerRecord>             getPeer(const PeerId& peerId);
    [[nodiscard]] Result<std::vector<PeerRecord>> listPeers();
    [[nodiscard]] Result<void>                   removePeer(const PeerId& peerId);
    [[nodiscard]] Result<PeerRecord>             discover(const PeerId& peerId);

private:
    std::shared_ptr<IPeerRepository> repo_;
    std::shared_ptr<IPeerDiscovery>  discovery_;
    std::shared_ptr<EventBus>        eventBus_;
};

}  // namespace p2p
