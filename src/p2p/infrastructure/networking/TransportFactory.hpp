#pragma once

// src/p2p/infrastructure/networking/TransportFactory.hpp

#include "p2p/ports/networking/ITransportFactory.hpp"

#include <boost/asio.hpp>

namespace p2p {

class TransportFactory : public ITransportFactory {
public:
    explicit TransportFactory(boost::asio::io_context& ioContext) noexcept
        : ioContext_{ioContext} {}

    [[nodiscard]] Result<std::unique_ptr<ITransport>>       create(const PeerEndpoint& endpoint) override;
    [[nodiscard]] Result<std::unique_ptr<IServerTransport>> createServer(Transport transportType) override;

private:
    boost::asio::io_context& ioContext_;
};

}  // namespace p2p
