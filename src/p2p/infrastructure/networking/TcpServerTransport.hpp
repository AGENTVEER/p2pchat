#pragma once

// src/p2p/infrastructure/networking/TcpServerTransport.hpp

#include "p2p/ports/networking/ITransport.hpp"

#include <boost/asio.hpp>
#include <memory>
#include <mutex>

namespace p2p {

class TcpServerTransport : public IServerTransport {
public:
    explicit TcpServerTransport(boost::asio::io_context& ioContext);
    ~TcpServerTransport() override;

    [[nodiscard]] Result<void>                       listen(std::uint16_t port) override;
    [[nodiscard]] Result<std::unique_ptr<ITransport>> accept() override;
    void                                             close() override;
    [[nodiscard]] bool                               isListening() const noexcept override;
    [[nodiscard]] std::uint16_t                      listeningPort() const noexcept override;

private:
    boost::asio::io_context&       ioContext_;
    boost::asio::ip::tcp::acceptor acceptor_;
    mutable std::mutex             mutex_;
    std::uint16_t                  port_{0};
    bool                           isListening_{false};
};

}  // namespace p2p
