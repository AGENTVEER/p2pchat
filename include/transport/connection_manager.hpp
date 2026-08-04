#pragma once

// ============================================================
// transport/connection_manager.hpp
// Manages all active TCP connections:
//   - Inbound accept loop
//   - Outbound dial with retry
//   - Connection pooling (one per peer)
//   - Broadcast + targeted send
//   - Cleanup of dead connections
// ============================================================

#include <functional>
#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/awaitable.hpp>

#include "common/types.hpp"
#include "common/config.hpp"
#include "transport/connection.hpp"
#include "crypto/crypto_manager.hpp"

namespace p2p::transport {

class ConnectionManager {
public:
    using ConnectionPtr = std::shared_ptr<Connection>;
    using OnMessage     = std::function<void(NodeId from, Bytes msg)>;

    ConnectionManager(boost::asio::io_context& ioc,
                      crypto::CryptoManager&   crypto,
                      const Config&            cfg,
                      std::shared_ptr<spdlog::logger> logger);
    ~ConnectionManager();

    // ── Lifecycle ─────────────────────────────────────────────
    boost::asio::awaitable<void> start_accept(uint16_t port);
    void stop();

    // ── Dial a peer ───────────────────────────────────────────
    // Starts the handshake; returns connection or nullptr on failure
    boost::asio::awaitable<ConnectionPtr> dial(
        const NodeInfo& peer,
        const crypto::IdentityKeyPair& local_identity,
        std::size_t max_retries = 5);

    // ── Send ──────────────────────────────────────────────────
    bool send_to(const NodeId& peer_id, Bytes msg);
    void broadcast(Bytes msg, const NodeId* exclude = nullptr);

    // ── Lookup ────────────────────────────────────────────────
    [[nodiscard]] ConnectionPtr find(const NodeId& id) const;
    [[nodiscard]] bool          is_connected(const NodeId& id) const;
    [[nodiscard]] std::vector<NodeId> connected_peers() const;
    [[nodiscard]] std::size_t   connection_count() const;

    // ── Callbacks ─────────────────────────────────────────────
    void on_message(OnMessage handler);

private:
    boost::asio::awaitable<void> accept_loop(
        boost::asio::ip::tcp::acceptor& acceptor);

    boost::asio::awaitable<void> perform_handshake_server(
        boost::asio::ip::tcp::socket sock,
        const crypto::IdentityKeyPair& local_identity);

    boost::asio::awaitable<ConnectionPtr> perform_handshake_client(
        boost::asio::ip::tcp::socket sock,
        const NodeInfo& peer,
        const crypto::IdentityKeyPair& local_identity);

    void register_connection(ConnectionPtr conn);
    void remove_connection(const NodeId& id, std::string_view reason);

    boost::asio::io_context&        ioc_;
    crypto::CryptoManager&          crypto_;
    const Config&                   cfg_;
    std::shared_ptr<spdlog::logger> logger_;

    mutable std::shared_mutex             conns_mutex_;
    std::unordered_map<NodeId,
        ConnectionPtr, NodeIdHash>        connections_;

    OnMessage                       msg_handler_;
    crypto::IdentityKeyPair         local_identity_;

    std::atomic<bool>               running_{false};
};

} // namespace p2p::transport
