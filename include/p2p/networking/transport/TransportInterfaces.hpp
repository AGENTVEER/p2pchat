#pragma once

#include "p2p/domain/peer/Peer.hpp"
#include "p2p/common/result/Result.hpp"
#include <vector>
#include <span>
#include <memory>
#include <functional>

namespace p2p::networking {

class ITransport {
public:
    virtual ~ITransport() = default;
    virtual common::Result<void> connect(const domain::PeerEndpoint& endpoint) = 0;
    virtual common::Result<void> send(std::span<const uint8_t> data) = 0;
    virtual void asyncReceive(std::function<void(common::Result<std::vector<uint8_t>>)> callback) = 0;
    virtual void close() = 0;
    [[nodiscard]] virtual bool isOpen() const = 0;
};

class IServerTransport {
public:
    virtual ~IServerTransport() = default;
    virtual common::Result<void> listen(uint16_t port) = 0;
    virtual void asyncAccept(std::function<void(common::Result<std::unique_ptr<ITransport>>)> callback) = 0;
    virtual void close() = 0;
    [[nodiscard]] virtual uint16_t listenPort() const = 0;
};

class IDatagramListener {
public:
    virtual ~IDatagramListener() = default;
    virtual void onDatagramReceived(const domain::PeerEndpoint& endpoint, std::span<const uint8_t> data) = 0;
};

class IDatagramSocket {
public:
    virtual ~IDatagramSocket() = default;
    virtual common::Result<void> bind(uint16_t port) = 0;
    virtual common::Result<void> sendTo(const domain::PeerEndpoint& endpoint, std::span<const uint8_t> data) = 0;
    virtual void setDatagramListener(std::shared_ptr<IDatagramListener> listener) = 0;
    virtual void close() = 0;
};

class ITransportFactory {
public:
    virtual ~ITransportFactory() = default;
    virtual common::Result<std::unique_ptr<ITransport>> create(const domain::PeerEndpoint& endpoint) = 0;
    virtual common::Result<std::unique_ptr<IServerTransport>> createServer(common::Transport transportType) = 0;
};

} // namespace p2p::networking
