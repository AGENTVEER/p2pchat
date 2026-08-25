// src/p2p/infrastructure/networking/UdpTransport.cpp

#include "p2p/infrastructure/networking/UdpTransport.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

UdpTransport::UdpTransport(boost::asio::io_context& ioContext)
    : ioContext_{&ioContext}, socket_{ioContext}, isOpen_{false} {}

UdpTransport::~UdpTransport() {
    close();
}

Result<void> UdpTransport::connect(const PeerEndpoint& endpoint) {
    std::lock_guard lock(mutex_);
    try {
        boost::asio::ip::udp::resolver resolver{*ioContext_};
        auto endpoints = resolver.resolve(endpoint.address, std::to_string(endpoint.port));
        remoteAsioEndpoint_ = *endpoints.begin();

        if (!socket_.is_open()) {
            socket_.open(remoteAsioEndpoint_.protocol());
        }

        isOpen_ = true;
        remoteEndpoint_ = endpoint;
        return {};
    } catch (const std::exception& ex) {
        return std::unexpected(Error::make(ErrorCode::ConnectionFailed, ex.what()));
    }
}

Result<void> UdpTransport::send(std::span<const std::byte> data) {
    std::lock_guard lock(mutex_);
    if (!isOpen_ || !socket_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "UDP socket is closed"));
    }

    boost::system::error_code ec;
    socket_.send_to(boost::asio::buffer(data.data(), data.size()), remoteAsioEndpoint_, 0, ec);
    if (ec) {
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ec.message()));
    }
    return {};
}

Result<std::vector<std::byte>> UdpTransport::receive(std::size_t maxBytes) {
    std::lock_guard lock(mutex_);
    if (!isOpen_ || !socket_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "UDP socket is closed"));
    }

    std::vector<std::byte> buf(maxBytes);
    boost::system::error_code ec;
    boost::asio::ip::udp::endpoint senderEp;
    std::size_t bytesRead = socket_.receive_from(boost::asio::buffer(buf.data(), buf.size()), senderEp, 0, ec);

    if (ec) {
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ec.message()));
    }

    buf.resize(bytesRead);
    return buf;
}

void UdpTransport::close() {
    std::lock_guard lock(mutex_);
    if (isOpen_ || socket_.is_open()) {
        boost::system::error_code ec;
        socket_.close(ec);
        isOpen_ = false;
    }
}

bool UdpTransport::isOpen() const noexcept {
    std::lock_guard lock(mutex_);
    return isOpen_ && socket_.is_open();
}

PeerEndpoint UdpTransport::remoteEndpoint() const {
    std::lock_guard lock(mutex_);
    return remoteEndpoint_;
}

}  // namespace p2p
