// src/p2p/infrastructure/networking/TransportFactory.cpp

#include "p2p/infrastructure/networking/TransportFactory.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/networking/QuicTransport.hpp"
#include "p2p/infrastructure/networking/TcpServerTransport.hpp"
#include "p2p/infrastructure/networking/TcpTransport.hpp"
#include "p2p/infrastructure/networking/UdpTransport.hpp"

namespace p2p {

Result<std::unique_ptr<ITransport>> TransportFactory::create(const PeerEndpoint& endpoint) {
    std::unique_ptr<ITransport> transport;
    if (endpoint.transport == Transport::TCP) {
        transport = std::make_unique<TcpTransport>(ioContext_);
    } else if (endpoint.transport == Transport::UDP) {
        transport = std::make_unique<UdpTransport>(ioContext_);
    } else if (endpoint.transport == Transport::QUIC) {
        transport = std::make_unique<QuicTransport>(ioContext_);
    } else {
        return std::unexpected(Error::make(ErrorCode::Unsupported, "Unsupported transport type"));
    }

    auto connRes = transport->connect(endpoint);
    if (!connRes.has_value()) {
        return std::unexpected(connRes.error());
    }

    return transport;
}

Result<std::unique_ptr<IServerTransport>> TransportFactory::createServer(Transport transportType) {
    if (transportType == Transport::TCP) {
        return std::make_unique<TcpServerTransport>(ioContext_);
    } else if (transportType == Transport::QUIC) {
        return std::make_unique<QuicServerTransport>(ioContext_);
    }
    return std::unexpected(Error::make(ErrorCode::Unsupported, "Unsupported server transport type"));
}

}  // namespace p2p
