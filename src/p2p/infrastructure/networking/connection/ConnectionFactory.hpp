#pragma once

// src/p2p/infrastructure/networking/connection/ConnectionFactory.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/ice/IICEAgent.hpp"
#include "p2p/domain/security/IHandshake.hpp"
#include "p2p/infrastructure/networking/connection/Connection.hpp"
#include "p2p/ports/networking/ITransportFactory.hpp"

#include <memory>
#include <span>

namespace p2p {

class IConnectionFactory {
public:
    virtual ~IConnectionFactory() noexcept = default;

    [[nodiscard]] virtual Result<std::unique_ptr<Connection>> establish(
        const PeerId& peerId, std::span<const PeerEndpoint> endpoints) = 0;
    [[nodiscard]] virtual Result<std::unique_ptr<Connection>> acceptInbound(
        std::unique_ptr<ITransport> transport) = 0;
};

class ConnectionFactory : public IConnectionFactory {
public:
    ConnectionFactory(
        std::shared_ptr<IICEAgent>         iceAgent,
        std::shared_ptr<ITransportFactory> transportFactory,
        std::shared_ptr<IHandshake>        handshake) noexcept;

    [[nodiscard]] Result<std::unique_ptr<Connection>> establish(
        const PeerId& peerId, std::span<const PeerEndpoint> endpoints) override;
    [[nodiscard]] Result<std::unique_ptr<Connection>> acceptInbound(
        std::unique_ptr<ITransport> transport) override;

private:
    std::shared_ptr<IICEAgent>         iceAgent_;
    std::shared_ptr<ITransportFactory> transportFactory_;
    std::shared_ptr<IHandshake>        handshake_;
};

}  // namespace p2p
