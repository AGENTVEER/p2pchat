#pragma once

// ============================================================
// dht/dht_node.hpp
// Kademlia DHT node — the main peer discovery engine.
//
// Implements all Kademlia RPCs and algorithms:
//   - PING  / PONG
//   - FIND_NODE  (iterative)
//   - FIND_VALUE (iterative)
//   - STORE  (with replication)
//   - Bootstrap join
//   - Periodic bucket refresh
//   - Value expiration
//   - Failure detection + node replacement
//
// All RPCs are coroutine-based via Boost.Asio.
// ============================================================

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/steady_timer.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/types.hpp"
#include "common/config.hpp"
#include "dht/routing_table.hpp"

namespace p2p::transport { class ConnectionManager; }

namespace p2p::dht {

// ── Stored value with TTL ─────────────────────────────────────
struct StoredValue {
    Bytes      data;
    TimePoint  stored_at;
    TimePoint  expires_at;
    NodeId     original_publisher;
    uint32_t   replication{1};
};

// ── In-flight RPC state ───────────────────────────────────────
struct PendingRpc {
    uint64_t  rpc_id;
    TimePoint sent_at;
    std::function<void(bool /*timeout*/)> on_timeout;
};

// ── Result of an iterative lookup ─────────────────────────────
struct LookupResult {
    bool                  found{false};
    std::optional<Bytes>  value;          // set when FIND_VALUE succeeds
    std::vector<NodeInfo> closest;        // K closest nodes
};

// ── Callbacks for application layer ──────────────────────────
using StoreCallback  = std::function<void(bool success)>;
using LookupCb       = std::function<void(LookupResult)>;

class DhtNode {
public:
    DhtNode(boost::asio::io_context& ioc,
            const NodeId& self_id,
            transport::ConnectionManager& conns,
            const Config& cfg,
            std::shared_ptr<spdlog::logger> logger);
    ~DhtNode();

    // ── Lifecycle ─────────────────────────────────────────────
    boost::asio::awaitable<void> start();
    void stop();

    // ── Bootstrap ─────────────────────────────────────────────
    // Join the network using the given bootstrap endpoints.
    boost::asio::awaitable<bool> bootstrap(
        const std::vector<NodeInfo>& bootstrap_nodes);

    // ── RPCs (called when we receive a DHT message) ───────────
    void handle_ping       (const NodeId& from, uint64_t rpc_id);
    void handle_pong       (const NodeId& from, uint64_t rpc_id);
    void handle_find_node  (const NodeId& from, uint64_t rpc_id, const NodeId& target);
    void handle_find_value (const NodeId& from, uint64_t rpc_id, ByteSpan key);
    void handle_store      (const NodeId& from, uint64_t rpc_id,
                            ByteSpan key, Bytes value, int64_t ttl_seconds);
    void handle_find_node_resp (const NodeId& from, uint64_t rpc_id,
                                const std::vector<NodeInfo>& nodes);
    void handle_find_value_resp(const NodeId& from, uint64_t rpc_id,
                                bool found,
                                const std::optional<Bytes>& value,
                                const std::vector<NodeInfo>& nodes);
    void handle_store_resp (const NodeId& from, uint64_t rpc_id, bool success);

    // ── High-level operations ─────────────────────────────────
    // Iterative FIND_NODE
    boost::asio::awaitable<std::vector<NodeInfo>> find_node(const NodeId& target);

    // Iterative FIND_VALUE
    boost::asio::awaitable<LookupResult> find_value(ByteSpan key);

    // STORE with replication
    boost::asio::awaitable<bool> store(ByteSpan key, Bytes value,
                                       int64_t ttl_seconds = VALUE_TTL.count());

    // Get local value (no network)
    [[nodiscard]] std::optional<Bytes> get_local(ByteSpan key) const;

    // Notify that a node was seen (update routing table)
    void on_node_seen(const NodeInfo& node);

    // Notify that a node is dead
    void on_node_failed(const NodeId& id);

    // ── Accessors ─────────────────────────────────────────────
    [[nodiscard]] RoutingTable& routing_table() noexcept { return routing_table_; }
    [[nodiscard]] const NodeId& self_id() const noexcept { return self_id_; }
    [[nodiscard]] std::size_t   stored_values() const;

private:
    // Iterative lookup implementation (shared by find_node / find_value)
    boost::asio::awaitable<LookupResult> iterative_lookup(
        const NodeId& target, bool find_value_mode, ByteSpan key);

    // Send a PING and wait for PONG (with timeout)
    boost::asio::awaitable<bool> ping(const NodeInfo& node);

    // Send a FIND_NODE RPC to one peer
    boost::asio::awaitable<std::vector<NodeInfo>> rpc_find_node(
        const NodeInfo& peer, const NodeId& target);

    // Send a FIND_VALUE RPC to one peer
    boost::asio::awaitable<std::pair<bool, std::optional<Bytes>>>
    rpc_find_value(const NodeInfo& peer, ByteSpan key);

    // Send a STORE RPC to one peer
    boost::asio::awaitable<bool> rpc_store(
        const NodeInfo& peer, ByteSpan key, ByteSpan value, int64_t ttl);

    // Periodic maintenance tasks
    boost::asio::awaitable<void> refresh_loop();
    boost::asio::awaitable<void> expire_values();
    boost::asio::awaitable<void> republish_values();

    void send_message(const NodeId& peer_id, Bytes serialized_msg);

    uint64_t next_rpc_id() noexcept { return ++rpc_counter_; }

    boost::asio::io_context&        ioc_;
    NodeId                          self_id_;
    transport::ConnectionManager&   conns_;
    const Config&                   cfg_;
    std::shared_ptr<spdlog::logger> logger_;

    RoutingTable                    routing_table_;

    // Local value store
    mutable std::shared_mutex       store_mutex_;
    std::unordered_map<std::string, StoredValue> store_;

    // In-flight RPC tracking
    std::mutex                      rpc_mutex_;
    std::unordered_map<uint64_t, PendingRpc> pending_rpcs_;
    std::atomic<uint64_t>           rpc_counter_{0};

    boost::asio::steady_timer       refresh_timer_;
    std::atomic<bool>               running_{false};
};

} // namespace p2p::dht
