#pragma once

// src/p2p/infrastructure/networking/UdpTransport.hpp

#include "p2p/ports/networking/ITransport.hpp"

#include <boost/asio.hpp>
#include <mutex>

namespace p2p {

class UdpTransport : public ITransport {
public:
    explicit UdpTransport(boost::asio::io_context& ioContext);
    ~UdpTransport() override;

    [[nodiscard]] Result<void>                   connect(const PeerEndpoint& endpoint) override;
    [[nodiscard]] Result<void>                   send(std::span<const std::byte> data) override;
    [[nodiscard]] Result<std::vector<std::byte>> receive(std::size_t maxBytes) override;
    void                                         close() override;
    [[nodiscard]] bool                           isOpen() const noexcept override;
    [[nodiscard]] PeerEndpoint                   remoteEndpoint() const override;

private:
    boost::asio::io_context*     ioContext_;
    boost::asio::ip::udp::socket socket_;
    boost::asio::ip::udp::endpoint remoteAsioEndpoint_;
    PeerEndpoint                 remoteEndpoint_;
    mutable std::mutex           mutex_;
    bool                         isOpen_{false};
};

}  // namespace p2p
