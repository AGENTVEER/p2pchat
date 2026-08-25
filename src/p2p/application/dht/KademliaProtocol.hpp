#pragma once

// src/p2p/application/dht/KademliaProtocol.hpp

#include "p2p/application/dht/DHTStorage.hpp"
#include "p2p/application/dht/RoutingTable.hpp"
#include "p2p/domain/identity/ISigner.hpp"
#include "p2p/ports/networking/IDatagramSocket.hpp"

#include <memory>

namespace p2p {

class KademliaProtocol : public IDatagramListener {
public:
    KademliaProtocol(
        PeerId                         selfId,
        PublicKey                      selfPubKey,
        std::shared_ptr<ISigner>       signer,
        std::shared_ptr<RoutingTable>  routingTable,
        std::shared_ptr<DHTStorage>    storage,
        std::shared_ptr<IDatagramSocket> socket) noexcept;

    void onDatagramReceived(const PeerEndpoint& endpoint, std::span<const std::byte> data) override;

    [[nodiscard]] Result<void> sendPing(const PeerEndpoint& endpoint);
    [[nodiscard]] Result<void> sendFindNode(const PeerEndpoint& endpoint, const PeerId& target);
    [[nodiscard]] Result<void> sendStore(const PeerEndpoint& endpoint, const DHTRecord& record);

private:
    PeerId                         selfId_;
    PublicKey                      selfPubKey_;
    std::shared_ptr<ISigner>       signer_;
    std::shared_ptr<RoutingTable>  routingTable_;
    std::shared_ptr<DHTStorage>    storage_;
    std::shared_ptr<IDatagramSocket> socket_;
};

}  // namespace p2p
