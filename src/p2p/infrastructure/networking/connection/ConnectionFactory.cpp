// src/p2p/infrastructure/networking/connection/ConnectionFactory.cpp

#include "p2p/infrastructure/networking/connection/ConnectionFactory.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

ConnectionFactory::ConnectionFactory(
    std::shared_ptr<IICEAgent>         iceAgent,
    std::shared_ptr<ITransportFactory> transportFactory,
    std::shared_ptr<IHandshake>        handshake) noexcept
    : iceAgent_{std::move(iceAgent)},
      transportFactory_{std::move(transportFactory)},
      handshake_{std::move(handshake)} {}

Result<std::unique_ptr<Connection>> ConnectionFactory::establish(
    const PeerId& peerId, std::span<const PeerEndpoint> endpoints) {
    if (endpoints.empty()) {
        return std::unexpected(Error::make(ErrorCode::InvalidArgument, "No endpoints provided for establish"));
    }

    // Try direct transport first, then fallback to ICE if available
    std::unique_ptr<ITransport> liveTransport;
    for (const auto& ep : endpoints) {
        auto tRes = transportFactory_->create(ep);
        if (tRes.has_value() && (*tRes)->isOpen()) {
            liveTransport = std::move(*tRes);
            break;
        }
    }

    if (!liveTransport && iceAgent_) {
        // Run ICE candidate gathering & connectivity check
        auto iceRes = iceAgent_->establish();
        if (iceRes.has_value()) {
            liveTransport = std::move(*iceRes);
        }
    }

    if (!liveTransport) {
        return std::unexpected(Error::make(ErrorCode::ConnectionFailed, "Failed to establish transport connection"));
    }

    // Perform mutual cryptographic handshake (INITIATOR)
    auto sessRes = handshake_->perform(*liveTransport, peerId, HandshakeRole::INITIATOR);
    if (!sessRes.has_value()) {
        liveTransport->close();
        return std::unexpected(sessRes.error());
    }

    auto conn = std::make_unique<Connection>(peerId, std::move(liveTransport), std::move(*sessRes));
    return conn;
}

Result<std::unique_ptr<Connection>> ConnectionFactory::acceptInbound(
    std::unique_ptr<ITransport> transport) {
    if (!transport || !transport->isOpen()) {
        return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "Inbound transport is closed"));
    }

    PeerId peerId{};
    // Perform mutual cryptographic handshake (RESPONDER)
    auto sessRes = handshake_->perform(*transport, peerId, HandshakeRole::RESPONDER);
    if (!sessRes.has_value()) {
        transport->close();
        return std::unexpected(sessRes.error());
    }

    auto finalPeerId = (*sessRes)->peerId();
    auto conn = std::make_unique<Connection>(finalPeerId, std::move(transport), std::move(*sessRes));
    return conn;
}

}  // namespace p2p
