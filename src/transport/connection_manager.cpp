// ============================================================
// transport/connection_manager.cpp
// Manages all TCP connections + handshake protocol
// ============================================================

#include "transport/connection_manager.hpp"

#include <spdlog/spdlog.h>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/write.hpp>
#include <boost/asio/connect.hpp>

#include "common/config.hpp"
#include "common/logger.hpp"

// Protobuf
#include "p2p.pb.h"

namespace p2p::transport {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;
using tcp      = asio::ip::tcp;

ConnectionManager::ConnectionManager(asio::io_context& ioc,
                                     crypto::CryptoManager& crypto,
                                     const Config& cfg,
                                     std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , crypto_(crypto)
    , cfg_(cfg)
    , logger_(std::move(logger))
{}

ConnectionManager::~ConnectionManager() {
    stop();
}

// ── Start accept loop ─────────────────────────────────────────

awaitable<void> ConnectionManager::start_accept(uint16_t port) {
    running_ = true;
    tcp::acceptor acceptor(ioc_, tcp::endpoint(tcp::v4(), port));
    acceptor.set_option(tcp::acceptor::reuse_address(true));

    logger_->info("Listening on TCP port {}", port);
    co_await accept_loop(acceptor);
}

awaitable<void> ConnectionManager::accept_loop(tcp::acceptor& acceptor) {
    while (running_) {
        try {
            auto sock = co_await acceptor.async_accept(use_awaitable);
            sock.set_option(tcp::no_delay(true));

            logger_->debug("Accepted connection from {}",
                sock.remote_endpoint().address().to_string());

            asio::co_spawn(ioc_,
                perform_handshake_server(std::move(sock), local_identity_),
                asio::detached);
        } catch (const std::exception& e) {
            if (running_) {
                logger_->error("accept_loop error: {}", e.what());
            }
        }
    }
}

// ── Handshake — server side ───────────────────────────────────

awaitable<void> ConnectionManager::perform_handshake_server(
    tcp::socket sock,
    const crypto::IdentityKeyPair& local_identity)
{
    try {
        // 1. Receive HandshakeRequest
        std::array<uint8_t, FrameHeader::SIZE> hdr_buf{};
        co_await asio::async_read(sock, asio::buffer(hdr_buf), use_awaitable);
        FrameHeader hdr = FrameHeader::decode(hdr_buf.data());

        Bytes payload(hdr.length);
        co_await asio::async_read(sock, asio::buffer(payload), use_awaitable);

        p2p::proto::Envelope env;
        if (!env.ParseFromArray(payload.data(), static_cast<int>(payload.size()))) {
            logger_->warn("Server handshake: failed to parse envelope");
            co_return;
        }

        if (!env.has_handshake_req()) {
            logger_->warn("Server handshake: expected HandshakeRequest");
            co_return;
        }

        const auto& req = env.handshake_req();

        // Version negotiation
        if (req.protocol_version() < PROTOCOL_MIN_VERSION) {
            logger_->warn("Incompatible protocol version {}",
                          req.protocol_version());
            co_return;
        }

        // Extract remote identity
        if (req.ed25519_pubkey().size() != crypto::ED25519_PUBKEY_SIZE ||
            req.x25519_pubkey().size()  != crypto::X25519_PUBKEY_SIZE) {
            logger_->warn("Server handshake: bad key sizes");
            co_return;
        }

        crypto::Ed25519PubKey remote_id_pk{};
        std::copy_n(req.ed25519_pubkey().begin(),
                    crypto::ED25519_PUBKEY_SIZE,
                    remote_id_pk.begin());
        crypto::X25519PubKey remote_x25519{};
        std::copy_n(req.x25519_pubkey().begin(),
                    crypto::X25519_PUBKEY_SIZE,
                    remote_x25519.begin());

        NodeId remote_id = crypto_.node_id_from_pubkey(remote_id_pk);

        // Generate ephemeral key + nonce for response
        auto ephemeral      = crypto_.generate_ephemeral();
        auto my_nonce       = crypto_.random_bytes(24);
        auto initiator_nonce = Bytes(req.nonce().begin(), req.nonce().end());

        // Derive session keys
        auto session = crypto_.derive_session_keys(
            ephemeral.sec, remote_x25519,
            false,             // we are responder
            initiator_nonce, my_nonce);

        // 2. Send HandshakeResponse
        p2p::proto::Envelope resp_env;
        resp_env.set_version(PROTOCOL_VERSION);
        resp_env.set_message_id(crypto_.random_uint64());
        resp_env.set_timestamp_ms(now_ms());
        resp_env.mutable_sender_id()->set_id(
            std::string(reinterpret_cast<const char*>(local_identity_.pub.data()),
                        local_identity_.pub.size()));

        auto* resp = resp_env.mutable_handshake_resp();
        resp->set_negotiated_version(PROTOCOL_VERSION);
        resp->set_ed25519_pubkey(
            std::string(reinterpret_cast<const char*>(local_identity.pub.data()),
                        local_identity.pub.size()));
        resp->set_x25519_pubkey(
            std::string(reinterpret_cast<const char*>(ephemeral.pub.data()),
                        ephemeral.pub.size()));
        resp->set_nonce(std::string(my_nonce.begin(), my_nonce.end()));
        resp->set_accepted(true);

        std::string serialized;
        resp_env.SerializeToString(&serialized);

        FrameHeader resp_hdr;
        resp_hdr.length  = static_cast<uint32_t>(serialized.size());
        resp_hdr.version = static_cast<uint8_t>(PROTOCOL_VERSION);

        std::array<uint8_t, FrameHeader::SIZE> resp_hdr_buf{};
        resp_hdr.encode(resp_hdr_buf.data());

        std::array<asio::const_buffer, 2> bufs{
            asio::buffer(resp_hdr_buf),
            asio::buffer(serialized)
        };
        co_await asio::async_write(sock, bufs, use_awaitable);

        // 3. Create and register the connection
        auto conn = std::make_shared<Connection>(
            std::move(sock),
            remote_id,
            std::move(session),
            cfg_.enable_compression,
            logger_);

        conn->on_message([this, remote_id](Bytes msg) {
            if (msg_handler_) msg_handler_(remote_id, std::move(msg));
        });
        conn->on_disconnect([this](NodeId id, std::string_view reason) {
            remove_connection(id, reason);
        });

        register_connection(conn);

        asio::co_spawn(ioc_, conn->run(), asio::detached);

        logger_->info("Peer {} connected (server-side)", remote_id.to_hex());

    } catch (const std::exception& e) {
        logger_->error("Server handshake failed: {}", e.what());
    }
}

// ── Dial (client side) ────────────────────────────────────────

awaitable<ConnectionManager::ConnectionPtr> ConnectionManager::dial(
    const NodeInfo& peer,
    const crypto::IdentityKeyPair& local_identity,
    std::size_t max_retries)
{
    try {
        // Check if already connected
        {
            std::shared_lock lock{conns_mutex_};
            auto it = connections_.find(peer.id);
            if (it != connections_.end() && it->second->is_alive()) {
                co_return it->second;
            }
        }

        // Establish TCP connection
        tcp::resolver resolver(ioc_);
        auto results = co_await resolver.async_resolve(
            peer.endpoint.host,
            std::to_string(peer.endpoint.port),
            use_awaitable);

        tcp::socket sock(ioc_);
        co_await asio::async_connect(sock, results, use_awaitable);
        sock.set_option(tcp::no_delay(true));

        auto conn = co_await perform_handshake_client(
            std::move(sock), peer, local_identity);

        co_return conn;

    } catch (const std::exception& e) {
        logger_->error("dial({}) failed: {}", peer.endpoint.to_string(), e.what());
        co_return nullptr;
    }
}

awaitable<ConnectionManager::ConnectionPtr>
ConnectionManager::perform_handshake_client(
    tcp::socket sock,
    const NodeInfo& peer,
    const crypto::IdentityKeyPair& local_identity)
{
    // Generate ephemeral key + nonce
    auto ephemeral   = crypto_.generate_ephemeral();
    auto my_nonce    = crypto_.random_bytes(24);

    // Build HandshakeRequest
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* req = env.mutable_handshake_req();
    req->set_protocol_version(PROTOCOL_VERSION);
    req->set_min_version(PROTOCOL_MIN_VERSION);
    req->set_ed25519_pubkey(
        std::string(reinterpret_cast<const char*>(local_identity.pub.data()),
                    local_identity.pub.size()));
    req->set_x25519_pubkey(
        std::string(reinterpret_cast<const char*>(ephemeral.pub.data()),
                    ephemeral.pub.size()));
    req->set_nonce(std::string(my_nonce.begin(), my_nonce.end()));
    req->add_capabilities("chat");
    req->add_capabilities("file");
    req->add_capabilities("group");

    std::string serialized;
    env.SerializeToString(&serialized);

    FrameHeader hdr;
    hdr.length  = static_cast<uint32_t>(serialized.size());
    hdr.version = static_cast<uint8_t>(PROTOCOL_VERSION);

    std::array<uint8_t, FrameHeader::SIZE> hdr_buf{};
    hdr.encode(hdr_buf.data());

    // Send request
    std::array<asio::const_buffer, 2> bufs{
        asio::buffer(hdr_buf),
        asio::buffer(serialized)
    };
    co_await asio::async_write(sock, bufs, use_awaitable);

    // Receive response
    std::array<uint8_t, FrameHeader::SIZE> resp_hdr_buf{};
    co_await asio::async_read(sock, asio::buffer(resp_hdr_buf), use_awaitable);
    FrameHeader resp_hdr = FrameHeader::decode(resp_hdr_buf.data());

    Bytes resp_payload(resp_hdr.length);
    co_await asio::async_read(sock, asio::buffer(resp_payload), use_awaitable);

    p2p::proto::Envelope resp_env;
    if (!resp_env.ParseFromArray(resp_payload.data(),
                                 static_cast<int>(resp_payload.size()))) {
        throw std::runtime_error("Client handshake: failed to parse response");
    }

    if (!resp_env.has_handshake_resp()) {
        throw std::runtime_error("Client handshake: expected HandshakeResponse");
    }

    const auto& resp = resp_env.handshake_resp();
    if (!resp.accepted()) {
        throw std::runtime_error("Client handshake: rejected — " +
                                 resp.reject_reason());
    }

    // Extract remote ephemeral key
    if (resp.x25519_pubkey().size() != crypto::X25519_PUBKEY_SIZE) {
        throw std::runtime_error("Client handshake: bad x25519 key size");
    }

    crypto::X25519PubKey remote_x25519{};
    std::copy_n(resp.x25519_pubkey().begin(),
                crypto::X25519_PUBKEY_SIZE,
                remote_x25519.begin());

    Bytes responder_nonce(resp.nonce().begin(), resp.nonce().end());

    // Derive session keys
    auto session = crypto_.derive_session_keys(
        ephemeral.sec, remote_x25519,
        true,          // we are initiator
        my_nonce, responder_nonce);

    // Create connection
    auto conn = std::make_shared<Connection>(
        std::move(sock),
        peer.id,
        std::move(session),
        cfg_.enable_compression,
        logger_);

    conn->on_message([this, peer_id = peer.id](Bytes msg) {
        if (msg_handler_) msg_handler_(peer_id, std::move(msg));
    });
    conn->on_disconnect([this](NodeId id, std::string_view reason) {
        remove_connection(id, reason);
    });

    register_connection(conn);
    asio::co_spawn(ioc_, conn->run(), asio::detached);

    logger_->info("Connected to peer {} (client-side)",
                  peer.id.to_hex());

    co_return conn;
}

// ── Stop ─────────────────────────────────────────────────────

void ConnectionManager::stop() {
    running_ = false;
    std::unique_lock lock{conns_mutex_};
    for (auto& [id, conn] : connections_) {
        conn->disconnect("shutdown");
    }
    connections_.clear();
}

// ── Send ─────────────────────────────────────────────────────

bool ConnectionManager::send_to(const NodeId& peer_id, Bytes msg) {
    std::shared_lock lock{conns_mutex_};
    auto it = connections_.find(peer_id);
    if (it == connections_.end() || !it->second->is_alive()) {
        return false;
    }
    it->second->send(std::move(msg));
    return true;
}

void ConnectionManager::broadcast(Bytes msg, const NodeId* exclude) {
    std::shared_lock lock{conns_mutex_};
    for (auto& [id, conn] : connections_) {
        if (exclude && id == *exclude) continue;
        if (conn->is_alive()) {
            conn->send(msg);  // copy intentional
        }
    }
}

// ── Lookup ────────────────────────────────────────────────────

ConnectionManager::ConnectionPtr
ConnectionManager::find(const NodeId& id) const {
    std::shared_lock lock{conns_mutex_};
    auto it = connections_.find(id);
    return (it != connections_.end()) ? it->second : nullptr;
}

bool ConnectionManager::is_connected(const NodeId& id) const {
    auto conn = find(id);
    return conn && conn->is_alive();
}

std::vector<NodeId> ConnectionManager::connected_peers() const {
    std::shared_lock lock{conns_mutex_};
    std::vector<NodeId> ids;
    ids.reserve(connections_.size());
    for (auto& [id, conn] : connections_) {
        if (conn->is_alive()) ids.push_back(id);
    }
    return ids;
}

std::size_t ConnectionManager::connection_count() const {
    std::shared_lock lock{conns_mutex_};
    return connections_.size();
}

// ── Callbacks ─────────────────────────────────────────────────

void ConnectionManager::on_message(OnMessage handler) {
    msg_handler_ = std::move(handler);
}

// ── Internal helpers ─────────────────────────────────────────

void ConnectionManager::register_connection(ConnectionPtr conn) {
    std::unique_lock lock{conns_mutex_};
    connections_.emplace(conn->remote_id(), std::move(conn));
}

void ConnectionManager::remove_connection(const NodeId& id,
                                           std::string_view reason) {
    {
        std::unique_lock lock{conns_mutex_};
        connections_.erase(id);
    }
    logger_->info("Peer {} disconnected: {}", id.to_hex(), reason);
}

} // namespace p2p::transport
