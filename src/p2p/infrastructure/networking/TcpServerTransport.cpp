// src/p2p/infrastructure/networking/TcpServerTransport.cpp

#include "p2p/infrastructure/networking/TcpServerTransport.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/networking/TcpTransport.hpp"

namespace p2p {

TcpServerTransport::TcpServerTransport(boost::asio::io_context& ioContext)
    : ioContext_{ioContext}, acceptor_{ioContext} {}

TcpServerTransport::~TcpServerTransport() {
    close();
}

Result<void> TcpServerTransport::listen(std::uint16_t port) {
    std::lock_guard lock(mutex_);
    try {
        boost::asio::ip::tcp::endpoint ep{boost::asio::ip::tcp::v4(), port};
        acceptor_.open(ep.protocol());
        acceptor_.set_option(boost::asio::ip::tcp::acceptor::reuse_address(true));
        acceptor_.bind(ep);
        acceptor_.listen();

        port_ = acceptor_.local_endpoint().port();
        isListening_ = true;
        return {};
    } catch (const std::exception& ex) {
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ex.what()));
    }
}

Result<std::unique_ptr<ITransport>> TcpServerTransport::accept() {
    boost::asio::ip::tcp::socket sock{ioContext_};
    boost::system::error_code ec;

    acceptor_.accept(sock, ec);
    if (ec) {
        return std::unexpected(Error::make(ErrorCode::NetworkFailure, ec.message()));
    }

    return std::make_unique<TcpTransport>(std::move(sock));
}

void TcpServerTransport::close() {
    std::lock_guard lock(mutex_);
    if (isListening_ || acceptor_.is_open()) {
        boost::system::error_code ec;
        acceptor_.close(ec);
        isListening_ = false;
    }
}

bool TcpServerTransport::isListening() const noexcept {
    std::lock_guard lock(mutex_);
    return isListening_ && acceptor_.is_open();
}

std::uint16_t TcpServerTransport::listeningPort() const noexcept {
    std::lock_guard lock(mutex_);
    return port_;
}

}  // namespace p2p
