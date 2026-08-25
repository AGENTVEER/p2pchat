#pragma once

// src/p2p/infrastructure/networking/connection/ConnectionManager.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/connection/IConnectionListener.hpp"
#include "p2p/domain/connection/IFrameSender.hpp"
#include "p2p/domain/connection/IReconnectionPolicy.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"
#include "p2p/domain/protocol/Frame.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionFactory.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionPool.hpp"
#include "p2p/ports/networking/ITransportFactory.hpp"

#include <memory>
#include <span>
#include <vector>

namespace p2p {

class ConnectionManager : public IFrameSender {
public:
    ConnectionManager(
        std::shared_ptr<IConnectionFactory>  factory,
        std::shared_ptr<ITransportFactory>   transportFactory,
        std::shared_ptr<IReconnectionPolicy> reconnectPolicy = nullptr,
        std::uint32_t                        maxConnections = 1000) noexcept;
    ~ConnectionManager() override;

    [[nodiscard]] Result<void> startListening(std::uint16_t port, Transport transportType = Transport::TCP);
    [[nodiscard]] Result<void> connect(const PeerId& peerId, std::span<const PeerEndpoint> endpoints);
    void                       disconnect(const PeerId& peerId);
    [[nodiscard]] Result<void> send(const PeerId& peerId, const Frame& frame) override;

    [[nodiscard]] Result<std::shared_ptr<Connection>> getConnection(const PeerId& peerId);
    [[nodiscard]] bool                                isConnected(const PeerId& peerId) const;
    void                                              setListener(std::shared_ptr<IConnectionListener> listener);
    void                                              stop();

private:
    ConnectionPool                       pool_;
    std::shared_ptr<IConnectionFactory>  factory_;
    std::shared_ptr<ITransportFactory>   transportFactory_;
    std::shared_ptr<IReconnectionPolicy> reconnectPolicy_;
    std::shared_ptr<IConnectionListener> listener_;
    std::vector<std::unique_ptr<IServerTransport>> serverTransports_;
    std::vector<std::thread>             acceptThreads_;
    std::atomic<bool>                    running_{true};

    void runAcceptLoop(IServerTransport& server);
};

}  // namespace p2p
