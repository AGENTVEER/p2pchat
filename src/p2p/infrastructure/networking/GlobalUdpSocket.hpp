#pragma once

// src/p2p/infrastructure/networking/GlobalUdpSocket.hpp

#include "p2p/ports/networking/IDatagramSocket.hpp"

#include <boost/asio.hpp>
#include <array>
#include <memory>
#include <mutex>

namespace p2p {

class GlobalUdpSocket : public IDatagramSocket, public std::enable_shared_from_this<GlobalUdpSocket> {
public:
    explicit GlobalUdpSocket(boost::asio::io_context& ioContext);
    ~GlobalUdpSocket() override;

    [[nodiscard]] Result<void> bind(std::uint16_t port) override;
    [[nodiscard]] Result<void> sendTo(const PeerEndpoint& endpoint, std::span<const std::byte> data) override;
    void                       setDatagramListener(std::shared_ptr<IDatagramListener> listener) override;
    void                       close() override;
    [[nodiscard]] bool         isBound() const noexcept override;
    [[nodiscard]] std::uint16_t boundPort() const noexcept override;

private:
    boost::asio::io_context&           ioContext_;
    boost::asio::ip::udp::socket       socket_;
    std::shared_ptr<IDatagramListener> listener_;
    mutable std::mutex                 mutex_;
    std::uint16_t                      port_{0};
    bool                               isBound_{false};
    std::array<std::byte, 65535>       rxBuffer_{};
    boost::asio::ip::udp::endpoint     remoteEndpoint_;

    void startReceive();
};

}  // namespace p2p
