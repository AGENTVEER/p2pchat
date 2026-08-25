// src/p2p/application/peer/PeerManager.cpp

#include "p2p/application/peer/PeerManager.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/domain/events/PeerEvents.hpp"

namespace p2p {

PeerManager::PeerManager(
    std::shared_ptr<IPeerRepository> repo,
    std::shared_ptr<IPeerDiscovery>  discovery,
    std::shared_ptr<EventBus>        eventBus) noexcept
    : repo_{std::move(repo)},
      discovery_{std::move(discovery)},
      eventBus_{std::move(eventBus)} {}

Result<void> PeerManager::addPeer(const PeerRecord& peer) {
    auto saveRes = repo_->save(peer);
    if (!saveRes.has_value()) return saveRes;

    if (eventBus_) {
        eventBus_->publish(PeerConnectedEvent{peer.peerId, peer.lastSeen});
    }
    return {};
}

Result<PeerRecord> PeerManager::getPeer(const PeerId& peerId) {
    return repo_->getById(peerId);
}

Result<std::vector<PeerRecord>> PeerManager::listPeers() {
    return repo_->listAll();
}

Result<void> PeerManager::removePeer(const PeerId& peerId) {
    auto delRes = repo_->deleteById(peerId);
    if (!delRes.has_value()) return delRes;

    if (eventBus_) {
        eventBus_->publish(PeerDisconnectedEvent{peerId, Timestamp::now()});
    }
    return {};
}

Result<PeerRecord> PeerManager::discover(const PeerId& peerId) {
    auto localRes = repo_->getById(peerId);
    if (localRes.has_value()) return localRes;

    if (discovery_) {
        auto discRes = discovery_->findPeer(peerId);
        if (discRes.has_value()) {
            (void)repo_->save(*discRes);
            return discRes;
        }
    }

    return std::unexpected(Error::make(ErrorCode::NotFound, "Peer discovery failed"));
}

}  // namespace p2p
