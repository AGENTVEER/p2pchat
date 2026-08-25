// src/p2p/infrastructure/networking/GlobalUdpSocket.cpp

#include "p2p/infrastructure/networking/GlobalUdpSocket.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

GlobalUdpSocket::GlobalUdpSocket(boost::asio::io_context& ioContext)
    : ioContext_{ioContext}, socket_{ioContext} {}

GlobalUdpSocket::~GlobalUdpSocket() {
    close();
}

Result<void> GlobalUdpSocket::bind(std::uint16_t port) {
    std::lock_guard lock(mutex_);
    try {
        boost::asio::ip::udp::endpoint ep{boost::asio::ip::udp::v4(), port};
        socket_.open(ep.protocol());
        socket_.set_option(boost::asio::ip::udp::socket::reuse_address(true));
        socket_.bind(ep);
        port_ = socket_.local_endpoint().port();
        isBound_ = true;

        startReceive();
        return {};
    } catch (const std::exception& ex) {
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ex.what()));
    }
}

void GlobalUdpSocket::startReceive() {
    socket_.async_receive_from(
        boost::asio::buffer(rxBuffer_.data(), rxBuffer_.size()),
        remoteEndpoint_,
        [this](boost::system::error_code ec, std::size_t bytesReceived) {
            if (!ec && bytesReceived > 0) {
                std::shared_ptr<IDatagramListener> l;
                {
                    std::lock_guard lock(mutex_);
                    l = listener_;
                }
                if (l) {
                    PeerEndpoint senderEp{
                        remoteEndpoint_.address().to_string(),
                        remoteEndpoint_.port(),
                        Transport::UDP
                    };
                    l->onDatagramReceived(
                        senderEp,
                        std::span<const std::byte>(rxBuffer_.data(), bytesReceived)
                    );
                }
            }
            if (!ec) {
                startReceive();
            }
        }
    );
}

Result<void> GlobalUdpSocket::sendTo(const PeerEndpoint& endpoint, std::span<const std::byte> data) {
    std::lock_guard lock(mutex_);
    if (!isBound_ || !socket_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "UDP socket is not bound"));
    }

    try {
        boost::asio::ip::udp::resolver resolver{ioContext_};
        auto endpoints = resolver.resolve(endpoint.address, std::to_string(endpoint.port));
        auto dest = *endpoints.begin();

        boost::system::error_code ec;
        socket_.send_to(boost::asio::buffer(data.data(), data.size()), dest, 0, ec);
        if (ec) {
            return std::unexpected(Error::make(ErrorCode::NetworkFailure, ec.message()));
        }
        return {};
    } catch (const std::exception& ex) {
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ex.what()));
    }
}

void GlobalUdpSocket::setDatagramListener(std::shared_ptr<IDatagramListener> listener) {
    std::lock_guard lock(mutex_);
    listener_ = std::move(listener);
}

void GlobalUdpSocket::close() {
    std::lock_guard lock(mutex_);
    if (isBound_ || socket_.is_open()) {
        boost::system::error_code ec;
        socket_.close(ec);
        isBound_ = false;
    }
}

bool GlobalUdpSocket::isBound() const noexcept {
    std::lock_guard lock(mutex_);
    return isBound_ && socket_.is_open();
}

std::uint16_t GlobalUdpSocket::boundPort() const noexcept {
    std::lock_guard lock(mutex_);
    return port_;
}

}  // namespace p2p
