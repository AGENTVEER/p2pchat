#pragma once

// src/p2p/application/dht/KademliaService.hpp

#include "p2p/application/dht/DHTStorage.hpp"
#include "p2p/application/dht/KademliaProtocol.hpp"
#include "p2p/application/dht/LookupService.hpp"
#include "p2p/application/dht/RoutingTable.hpp"
#include "p2p/domain/dht/IKademliaService.hpp"
#include "p2p/ports/discovery/IPeerDiscovery.hpp"
#include "p2p/ports/persistence/IPeerRepository.hpp"

#include <memory>

namespace p2p {

class KademliaService : public IKademliaService, public IPeerDiscovery {
public:
    KademliaService(
        PeerId                           selfId,
        std::shared_ptr<RoutingTable>     routingTable,
        std::shared_ptr<DHTStorage>       storage,
        std::shared_ptr<LookupService>    lookupService,
        std::shared_ptr<KademliaProtocol> protocol,
        std::shared_ptr<IPeerRepository>  peerRepo) noexcept;

    [[nodiscard]] Result<void>       joinNetwork(const PeerEndpoint& bootstrap) override;
    [[nodiscard]] Result<PeerRecord> findPeer(const PeerId& peerId) override;
    [[nodiscard]] Result<void>       storePeer(const PeerRecord& record) override;

    [[nodiscard]] std::shared_ptr<RoutingTable> routingTable() const noexcept { return routingTable_; }
    [[nodiscard]] std::shared_ptr<DHTStorage>   storage() const noexcept { return storage_; }

private:
    PeerId                           selfId_;
    std::shared_ptr<RoutingTable>     routingTable_;
    std::shared_ptr<DHTStorage>       storage_;
    std::shared_ptr<LookupService>    lookupService_;
    std::shared_ptr<KademliaProtocol> protocol_;
    std::shared_ptr<IPeerRepository>  peerRepo_;
};

}  // namespace p2p
