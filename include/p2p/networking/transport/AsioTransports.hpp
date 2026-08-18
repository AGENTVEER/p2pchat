#pragma once

#include "p2p/networking/transport/TransportInterfaces.hpp"
#include "p2p/logging/Logger.hpp"
#include <boost/asio.hpp>
#include <memory>
#include <array>

namespace p2p::networking {

using boost::asio::ip::tcp;
using boost::asio::ip::udp;

class AsioTcpTransport : public ITransport, public std::enable_shared_from_this<AsioTcpTransport> {
public:
    explicit AsioTcpTransport(boost::asio::io_context& ioc)
        : socket_(ioc), strand_(boost::asio::make_strand(ioc)) {}

    explicit AsioTcpTransport(tcp::socket socket)
        : socket_(std::move(socket)), strand_(boost::asio::make_strand(socket_.get_executor())) {}

    ~AsioTcpTransport() override {
        close();
    }

    common::Result<void> connect(const domain::PeerEndpoint& endpoint) override {
        boost::system::error_code ec;
        auto resolver = tcp::resolver(socket_.get_executor());
        auto endpoints = resolver.resolve(endpoint.address, std::to_string(endpoint.port), ec);
        if (ec) {
            return common::Error(common::ErrorCode::NetworkError, ec.message());
        }

        boost::asio::connect(socket_, endpoints, ec);
        if (ec) {
            return common::Error(common::ErrorCode::ConnectionFailed, ec.message());
        }
        return common::Result<void>::ok();
    }

    common::Result<void> send(std::span<const uint8_t> data) override {
        if (!isOpen()) {
            return common::Error(common::ErrorCode::ConnectionClosed, "Socket is closed");
        }

        boost::system::error_code ec;
        uint32_t len = static_cast<uint32_t>(data.size());
        uint32_t netLen = boost::asio::detail::socket_ops::host_to_network_long(len);

        std::array<boost::asio::const_buffer, 2> bufs = {
            boost::asio::buffer(&netLen, sizeof(netLen)),
            boost::asio::buffer(data.data(), data.size())
        };

        boost::asio::write(socket_, bufs, ec);
        if (ec) {
            return common::Error(common::ErrorCode::NetworkError, ec.message());
        }
        return common::Result<void>::ok();
    }

    void asyncReceive(std::function<void(common::Result<std::vector<uint8_t>>)> callback) override {
        if (!isOpen()) {
            callback(common::Error(common::ErrorCode::ConnectionClosed, "Socket is closed"));
            return;
        }

        auto self = shared_from_this();
        auto lenBuf = std::make_shared<uint32_t>(0);

        boost::asio::async_read(
            socket_,
            boost::asio::buffer(lenBuf.get(), sizeof(uint32_t)),
            boost::asio::bind_executor(strand_, [this, self, lenBuf, callback](const boost::system::error_code& ec, std::size_t) {
                if (ec) {
                    callback(common::Error(common::ErrorCode::NetworkError, ec.message()));
                    return;
                }

                uint32_t len = boost::asio::detail::socket_ops::network_to_host_long(*lenBuf);
                if (len > 10 * 1024 * 1024) { // 10MB sanity bound
                    callback(common::Error(common::ErrorCode::ProtocolViolation, "Frame too large"));
                    return;
                }

                auto dataBuf = std::make_shared<std::vector<uint8_t>>(len);
                boost::asio::async_read(
                    socket_,
                    boost::asio::buffer(dataBuf->data(), dataBuf->size()),
                    boost::asio::bind_executor(strand_, [this, self, dataBuf, callback](const boost::system::error_code& ec2, std::size_t) {
                        if (ec2) {
                            callback(common::Error(common::ErrorCode::NetworkError, ec2.message()));
                            return;
                        }
                        callback(std::move(*dataBuf));
                    })
                );
            })
        );
    }

    void close() override {
        boost::system::error_code ec;
        if (socket_.is_open()) {
            socket_.shutdown(tcp::socket::shutdown_both, ec);
            socket_.close(ec);
        }
    }

    [[nodiscard]] bool isOpen() const override {
        return socket_.is_open();
    }

private:
    tcp::socket socket_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;
};

class AsioTcpServerTransport : public IServerTransport {
public:
    explicit AsioTcpServerTransport(boost::asio::io_context& ioc)
        : ioc_(ioc), acceptor_(ioc) {}

    ~AsioTcpServerTransport() override {
        close();
    }

    common::Result<void> listen(uint16_t port) override {
        boost::system::error_code ec;
        tcp::endpoint ep(tcp::v4(), port);
        acceptor_.open(ep.protocol(), ec);
        if (ec) return common::Error(common::ErrorCode::NetworkError, ec.message());

        acceptor_.set_option(tcp::acceptor::reuse_address(true), ec);
        acceptor_.bind(ep, ec);
        if (ec) return common::Error(common::ErrorCode::NetworkError, ec.message());

        acceptor_.listen(boost::asio::socket_base::max_listen_connections, ec);
        if (ec) return common::Error(common::ErrorCode::NetworkError, ec.message());

        listenPort_ = acceptor_.local_endpoint().port();
        return common::Result<void>::ok();
    }

    void asyncAccept(std::function<void(common::Result<std::unique_ptr<ITransport>>)> callback) override {
        acceptor_.async_accept([this, callback](const boost::system::error_code& ec, tcp::socket socket) {
            if (ec) {
                callback(common::Error(common::ErrorCode::NetworkError, ec.message()));
                return;
            }
            callback(std::make_unique<AsioTcpTransport>(std::move(socket)));
        });
    }

    void close() override {
        boost::system::error_code ec;
        if (acceptor_.is_open()) {
            acceptor_.close(ec);
        }
    }

    [[nodiscard]] uint16_t listenPort() const override {
        return listenPort_;
    }

private:
    boost::asio::io_context& ioc_;
    tcp::acceptor acceptor_;
    uint16_t listenPort_{0};
};

class AsioUdpDatagramSocket : public IDatagramSocket, public std::enable_shared_from_this<AsioUdpDatagramSocket> {
public:
    explicit AsioUdpDatagramSocket(boost::asio::io_context& ioc)
        : socket_(ioc), strand_(boost::asio::make_strand(ioc)) {}

    ~AsioUdpDatagramSocket() override {
        close();
    }

    common::Result<void> bind(uint16_t port) override {
        boost::system::error_code ec;
        udp::endpoint ep(udp::v4(), port);
        socket_.open(ep.protocol(), ec);
        if (ec) return common::Error(common::ErrorCode::NetworkError, ec.message());

        socket_.set_option(udp::socket::reuse_address(true), ec);
        socket_.bind(ep, ec);
        if (ec) return common::Error(common::ErrorCode::NetworkError, ec.message());

        startReceive();
        return common::Result<void>::ok();
    }

    common::Result<void> sendTo(const domain::PeerEndpoint& endpoint, std::span<const uint8_t> data) override {
        boost::system::error_code ec;
        auto resolver = udp::resolver(socket_.get_executor());
        auto eps = resolver.resolve(endpoint.address, std::to_string(endpoint.port), ec);
        if (ec || eps.empty()) {
            return common::Error(common::ErrorCode::NetworkError, "Failed to resolve UDP destination");
        }

        socket_.send_to(boost::asio::buffer(data.data(), data.size()), *eps.begin(), 0, ec);
        if (ec) return common::Error(common::ErrorCode::NetworkError, ec.message());
        return common::Result<void>::ok();
    }

    void setDatagramListener(std::shared_ptr<IDatagramListener> listener) override {
        listener_ = std::move(listener);
    }

    void close() override {
        boost::system::error_code ec;
        if (socket_.is_open()) {
            socket_.close(ec);
        }
    }

private:
    void startReceive() {
        auto self = shared_from_this();
        socket_.async_receive_from(
            boost::asio::buffer(recvBuffer_.data(), recvBuffer_.size()),
            senderEndpoint_,
            boost::asio::bind_executor(strand_, [this, self](const boost::system::error_code& ec, std::size_t bytesReceived) {
                if (!ec && bytesReceived > 0 && listener_) {
                    domain::PeerEndpoint ep;
                    ep.address = senderEndpoint_.address().to_string();
                    ep.port = senderEndpoint_.port();
                    ep.transport = common::Transport::Udp;

                    listener_->onDatagramReceived(ep, {recvBuffer_.data(), bytesReceived});
                }
                if (socket_.is_open()) {
                    startReceive();
                }
            })
        );
    }

    udp::socket socket_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;
    std::shared_ptr<IDatagramListener> listener_;
    udp::endpoint senderEndpoint_;
    std::array<uint8_t, 65536> recvBuffer_{};
};

class AsioTransportFactory : public ITransportFactory {
public:
    explicit AsioTransportFactory(boost::asio::io_context& ioc) : ioc_(ioc) {}

    common::Result<std::unique_ptr<ITransport>> create(const domain::PeerEndpoint& /*endpoint*/) override {
        return std::make_unique<AsioTcpTransport>(ioc_);
    }

    common::Result<std::unique_ptr<IServerTransport>> createServer(common::Transport /*transportType*/) override {
        return std::make_unique<AsioTcpServerTransport>(ioc_);
    }

private:
    boost::asio::io_context& ioc_;
};

} // namespace p2p::networking
