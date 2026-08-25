// src/p2p/infrastructure/networking/TcpTransport.cpp

#include "p2p/infrastructure/networking/TcpTransport.hpp"
#include "p2p/common/Error.hpp"

#include <boost/asio/write.hpp>
#include <boost/asio/read.hpp>

namespace p2p {

TcpTransport::TcpTransport(boost::asio::io_context& ioContext)
    : ioContext_{&ioContext}, socket_{ioContext}, isOpen_{false} {}

TcpTransport::TcpTransport(boost::asio::ip::tcp::socket socket)
    : ioContext_{nullptr}, socket_{std::move(socket)}, isOpen_{socket_.is_open()} {
    try {
        auto ep = socket_.remote_endpoint();
        remoteEndpoint_ = PeerEndpoint{ep.address().to_string(), ep.port(), Transport::TCP};
    } catch (...) {}
}

TcpTransport::~TcpTransport() {
    close();
}

Result<void> TcpTransport::connect(const PeerEndpoint& endpoint) {
    std::lock_guard lock(mutex_);
    try {
        if (!ioContext_) {
            return std::unexpected(Error::make(ErrorCode::InvalidState, "No io_context available for connect"));
        }

        boost::asio::ip::tcp::resolver resolver{*ioContext_};
        auto endpoints = resolver.resolve(endpoint.address, std::to_string(endpoint.port));

        boost::system::error_code ec;
        boost::asio::connect(socket_, endpoints, ec);
        if (ec) {
            return std::unexpected(Error::make(ErrorCode::ConnectionFailed, ec.message()));
        }

        isOpen_ = true;
        remoteEndpoint_ = endpoint;
        return {};
    } catch (const std::exception& ex) {
        return std::unexpected(Error::make(ErrorCode::ConnectionFailed, ex.what()));
    }
}

Result<void> TcpTransport::send(std::span<const std::byte> data) {
    std::lock_guard lock(mutex_);
    if (!isOpen_ || !socket_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "Socket is closed"));
    }

    boost::system::error_code ec;
    boost::asio::write(socket_, boost::asio::buffer(data.data(), data.size()), ec);
    if (ec) {
        isOpen_ = false;
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ec.message()));
    }
    return {};
}

Result<std::vector<std::byte>> TcpTransport::receive(std::size_t maxBytes) {
    std::lock_guard lock(mutex_);
    if (!isOpen_ || !socket_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "Socket is closed"));
    }

    std::vector<std::byte> buf(maxBytes);
    boost::system::error_code ec;
    std::size_t bytesRead = socket_.read_some(boost::asio::buffer(buf.data(), buf.size()), ec);

    if (ec) {
        if (ec == boost::asio::error::eof) {
            isOpen_ = false;
            return std::unexpected(Error::make(ErrorCode::ConnectionClosed, "Peer disconnected"));
        }
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ec.message()));
    }

    buf.resize(bytesRead);
    return buf;
}

void TcpTransport::close() {
    std::lock_guard lock(mutex_);
    if (isOpen_ || socket_.is_open()) {
        boost::system::error_code ec;
        socket_.shutdown(boost::asio::ip::tcp::socket::shutdown_both, ec);
        socket_.close(ec);
        isOpen_ = false;
    }
}

bool TcpTransport::isOpen() const noexcept {
    std::lock_guard lock(mutex_);
    return isOpen_ && socket_.is_open();
}

PeerEndpoint TcpTransport::remoteEndpoint() const {
    std::lock_guard lock(mutex_);
    return remoteEndpoint_;
}

}  // namespace p2p
