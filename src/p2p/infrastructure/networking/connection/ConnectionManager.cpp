// src/p2p/infrastructure/networking/connection/ConnectionManager.cpp

#include "p2p/infrastructure/networking/connection/ConnectionManager.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

ConnectionManager::ConnectionManager(
    std::shared_ptr<IConnectionFactory>  factory,
    std::shared_ptr<ITransportFactory>   transportFactory,
    std::shared_ptr<IReconnectionPolicy> reconnectPolicy,
    std::uint32_t                        maxConnections) noexcept
    : pool_{maxConnections},
      factory_{std::move(factory)},
      transportFactory_{std::move(transportFactory)},
      reconnectPolicy_{std::move(reconnectPolicy)} {}

ConnectionManager::~ConnectionManager() {
    stop();
}

Result<void> ConnectionManager::startListening(std::uint16_t port, Transport transportType) {
    auto serverRes = transportFactory_->createServer(transportType);
    if (!serverRes.has_value()) {
        return std::unexpected(serverRes.error());
    }

    auto server = std::move(*serverRes);
    auto listenRes = server->listen(port);
    if (!listenRes.has_value()) {
        return std::unexpected(listenRes.error());
    }

    auto* serverPtr = server.get();
    serverTransports_.push_back(std::move(server));
    acceptThreads_.emplace_back([this, serverPtr] { runAcceptLoop(*serverPtr); });
    return {};
}

void ConnectionManager::runAcceptLoop(IServerTransport& server) {
    while (running_ && server.isListening()) {
        auto acceptRes = server.accept();
        if (!acceptRes.has_value()) {
            break;
        }

        auto inboundTransport = std::move(*acceptRes);
        auto connRes = factory_->acceptInbound(std::move(inboundTransport));
        if (connRes.has_value()) {
            auto conn = std::move(*connRes);
            const auto peerId = conn->peerId();
            if (listener_) {
                conn->setListener(listener_);
            }
            conn->startReadLoop();
            (void)pool_.add(peerId, std::move(conn));
        }
    }
}

Result<void> ConnectionManager::connect(const PeerId& peerId, std::span<const PeerEndpoint> endpoints) {
    if (pool_.contains(peerId)) {
        return {}; // already connected
    }

    auto connRes = factory_->establish(peerId, endpoints);
    if (!connRes.has_value()) {
        return std::unexpected(connRes.error());
    }

    auto conn = std::move(*connRes);
    if (listener_) {
        conn->setListener(listener_);
    }
    conn->startReadLoop();
    return pool_.add(peerId, std::move(conn));
}

void ConnectionManager::disconnect(const PeerId& peerId) {
    pool_.remove(peerId);
}

Result<void> ConnectionManager::send(const PeerId& peerId, const Frame& frame) {
    auto connRes = pool_.get(peerId);
    if (!connRes.has_value()) {
        return std::unexpected(connRes.error());
    }
    return (*connRes)->send(frame);
}

Result<std::shared_ptr<Connection>> ConnectionManager::getConnection(const PeerId& peerId) {
    return pool_.get(peerId);
}

bool ConnectionManager::isConnected(const PeerId& peerId) const {
    return pool_.contains(peerId);
}

void ConnectionManager::setListener(std::shared_ptr<IConnectionListener> listener) {
    listener_ = std::move(listener);
}

void ConnectionManager::stop() {
    running_ = false;
    for (auto& server : serverTransports_) {
        if (server) server->close();
    }
    for (auto& t : acceptThreads_) {
        if (t.joinable()) t.join();
    }
    acceptThreads_.clear();
    serverTransports_.clear();
    pool_.clear();
}

}  // namespace p2p
