#pragma once

// src/p2p/infrastructure/networking/TcpTransport.hpp

#include "p2p/ports/networking/ITransport.hpp"

#include <boost/asio.hpp>
#include <memory>
#include <mutex>

namespace p2p {

class TcpTransport : public ITransport {
public:
    explicit TcpTransport(boost::asio::io_context& ioContext);
    explicit TcpTransport(boost::asio::ip::tcp::socket socket);
    ~TcpTransport() override;

    [[nodiscard]] Result<void>                   connect(const PeerEndpoint& endpoint) override;
    [[nodiscard]] Result<void>                   send(std::span<const std::byte> data) override;
    [[nodiscard]] Result<std::vector<std::byte>> receive(std::size_t maxBytes) override;
    void                                         close() override;
    [[nodiscard]] bool                           isOpen() const noexcept override;
    [[nodiscard]] PeerEndpoint                   remoteEndpoint() const override;

    boost::asio::ip::tcp::socket& socket() noexcept { return socket_; }

private:
    boost::asio::io_context*     ioContext_{nullptr};
    boost::asio::ip::tcp::socket socket_;
    mutable std::mutex           mutex_;
    PeerEndpoint                 remoteEndpoint_;
    bool                         isOpen_{false};
};

}  // namespace p2p
