#pragma once

#include "p2p/networking/connection/Connection.hpp"
#include "p2p/networking/handshake/Handshake.hpp"
#include "p2p/networking/ice/ICEAgent.hpp"
#include <vector>

namespace p2p::networking {

class IConnectionFactory {
public:
    virtual ~IConnectionFactory() = default;
    virtual common::Result<std::shared_ptr<Connection>> establish(
        const common::PeerId& peerId, const std::vector<domain::PeerEndpoint>& endpoints) = 0;
    virtual common::Result<std::shared_ptr<Connection>> acceptInbound(std::unique_ptr<ITransport> transport) = 0;
};

class ConnectionFactory : public IConnectionFactory {
public:
    ConnectionFactory(std::shared_ptr<IICEAgent> iceAgent,
                      std::shared_ptr<ITransportFactory> transportFactory,
                      std::shared_ptr<IHandshake> handshake,
                      std::shared_ptr<IFrameCodec> codec)
        : iceAgent_(std::move(iceAgent)),
          transportFactory_(std::move(transportFactory)),
          handshake_(std::move(handshake)),
          codec_(std::move(codec)) {}

    common::Result<std::shared_ptr<Connection>> establish(
        const common::PeerId& peerId, const std::vector<domain::PeerEndpoint>& endpoints) override {
        
        if (endpoints.empty()) {
            return common::Error(common::ErrorCode::InvalidArguments, "No endpoints provided for connection");
        }

        // Try direct transport first
        auto transportRes = transportFactory_->create(endpoints.front());
        if (!transportRes.isOk()) return transportRes.error();
        auto transport = std::move(transportRes.value());

        auto connRes = transport->connect(endpoints.front());
        if (!connRes.isOk()) {
            // Fallback to ICE traversal
            auto iceRes = iceAgent_->establish();
            if (!iceRes.isOk()) return iceRes.error();
            transport = std::move(iceRes.value());
        }

        // Perform mutual crypto handshake as Initiator
        auto sessionRes = handshake_->perform(*transport, peerId, common::HandshakeRole::Initiator);
        if (!sessionRes.isOk()) return sessionRes.error();

        return std::make_shared<Connection>(peerId, std::move(transport), std::move(sessionRes.value()), codec_);
    }

    common::Result<std::shared_ptr<Connection>> acceptInbound(std::unique_ptr<ITransport> transport) override {
        common::PeerId unknownPeer{};
        auto sessionRes = handshake_->perform(*transport, unknownPeer, common::HandshakeRole::Responder);
        if (!sessionRes.isOk()) return sessionRes.error();

        auto session = std::move(sessionRes.value());
        auto peerId = session->peerId();

        return std::make_shared<Connection>(peerId, std::move(transport), std::move(session), codec_);
    }

private:
    std::shared_ptr<IICEAgent> iceAgent_;
    std::shared_ptr<ITransportFactory> transportFactory_;
    std::shared_ptr<IHandshake> handshake_;
    std::shared_ptr<IFrameCodec> codec_;
};

class ConnectionManager : public IFrameSender {
public:
    ConnectionManager(std::shared_ptr<ConnectionPool> pool,
                      std::shared_ptr<IConnectionFactory> factory,
                      std::shared_ptr<ITransportFactory> transportFactory)
        : pool_(std::move(pool)),
          factory_(std::move(factory)),
          transportFactory_(std::move(transportFactory)) {}

    void setListener(std::shared_ptr<IConnectionListener> listener) {
        listener_ = std::move(listener);
    }

    common::Result<void> startListening(const std::vector<uint16_t>& ports) {
        for (uint16_t port : ports) {
            auto serverRes = transportFactory_->createServer(common::Transport::Tcp);
            if (!serverRes.isOk()) return serverRes.error();
            
            auto server = std::move(serverRes.value());
            auto listenRes = server->listen(port);
            if (!listenRes.isOk()) return listenRes.error();

            startAcceptLoop(server.get());
            servers_.push_back(std::move(server));
        }
        return common::Result<void>::ok();
    }

    common::Result<void> connect(const common::PeerId& peerId, const std::vector<domain::PeerEndpoint>& endpoints) {
        if (pool_->contains(peerId)) {
            return common::Result<void>::ok();
        }

        auto connRes = factory_->establish(peerId, endpoints);
        if (!connRes.isOk()) return connRes.error();

        auto conn = std::move(connRes.value());
        conn->setListener(listener_);
        conn->startReadLoop();

        return pool_->add(peerId, std::move(conn));
    }

    void disconnect(const common::PeerId& peerId) {
        auto connRes = pool_->get(peerId);
        if (connRes.isOk()) {
            connRes.value()->close();
            pool_->remove(peerId);
        }
    }

    common::Result<void> send(const common::PeerId& peerId, const Frame& frame) override {
        auto connRes = pool_->get(peerId);
        if (!connRes.isOk()) return connRes.error();
        return connRes.value()->send(frame);
    }

    [[nodiscard]] bool isConnected(const common::PeerId& peerId) const {
        return pool_->contains(peerId);
    }

    [[nodiscard]] common::Result<std::shared_ptr<Connection>> getConnection(const common::PeerId& peerId) {
        return pool_->get(peerId);
    }

    void shutdown() {
        for (auto& s : servers_) {
            s->close();
        }
        servers_.clear();
        pool_->clear();
    }

private:
    void startAcceptLoop(IServerTransport* server) {
        server->asyncAccept([this, server](common::Result<std::unique_ptr<ITransport>> res) {
            if (res.isOk()) {
                auto connRes = factory_->acceptInbound(std::move(res.value()));
                if (connRes.isOk()) {
                    auto conn = std::move(connRes.value());
                    conn->setListener(listener_);
                    conn->startReadLoop();
                    pool_->add(conn->peerId(), std::move(conn));
                }
            }
            startAcceptLoop(server);
        });
    }

    std::shared_ptr<ConnectionPool> pool_;
    std::shared_ptr<IConnectionFactory> factory_;
    std::shared_ptr<ITransportFactory> transportFactory_;
    std::shared_ptr<IConnectionListener> listener_;
    std::vector<std::unique_ptr<IServerTransport>> servers_;
};

} // namespace p2p::networking
