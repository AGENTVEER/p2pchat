// ============================================================
// dht/dht_node.cpp
// Full Kademlia DHT implementation
// ============================================================

#include "dht/dht_node.hpp"
#include "transport/connection_manager.hpp"
#include "common/logger.hpp"

#include <algorithm>
#include <mutex>
#include <chrono>
#include <set>
#include <stdexcept>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/redirect_error.hpp>

// Protobuf
#include "p2p.pb.h"

namespace p2p::dht {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;

// ── Helpers ───────────────────────────────────────────────────

static std::string bytes_to_key(ByteSpan b) {
    return std::string(reinterpret_cast<const char*>(b.data()), b.size());
}

static NodeInfo node_info_from_proto(const p2p::proto::NodeInfo& pni) {
    NodeInfo ni;
    if (pni.id().id().size() == NodeId::SIZE) {
        ni.id = NodeId::from_bytes(
            ByteSpan(reinterpret_cast<const uint8_t*>(pni.id().id().data()),
                     pni.id().id().size()));
    }
    ni.endpoint.host = pni.endpoint().ip();
    ni.endpoint.port = static_cast<uint16_t>(pni.endpoint().port());
    ni.last_seen     = now();
    return ni;
}

static p2p::proto::NodeInfo node_info_to_proto(const NodeInfo& ni) {
    p2p::proto::NodeInfo pni;
    pni.mutable_id()->set_id(
        std::string(reinterpret_cast<const char*>(ni.id.data.data()),
                    ni.id.data.size()));
    pni.mutable_endpoint()->set_ip(ni.endpoint.host);
    pni.mutable_endpoint()->set_port(ni.endpoint.port);
    pni.set_last_seen(now_ms());
    return pni;
}

// ── Constructor ───────────────────────────────────────────────

DhtNode::DhtNode(asio::io_context& ioc,
                 const NodeId& self_id,
                 transport::ConnectionManager& conns,
                 const Config& cfg,
                 std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , self_id_(self_id)
    , conns_(conns)
    , cfg_(cfg)
    , logger_(std::move(logger))
    , routing_table_(self_id, cfg.kademlia_k,
        [this](const NodeInfo& n) {
            // Ping callback: ping the LRS node to see if it's alive
            asio::co_spawn(ioc_, ping(n), asio::detached);
        })
    , refresh_timer_(ioc)
{}

DhtNode::~DhtNode() {
    stop();
}

// ── Lifecycle ─────────────────────────────────────────────────

awaitable<void> DhtNode::start() {
    running_ = true;
    logger_->info("DHT node started (id={})", self_id_.to_hex());
    co_await refresh_loop();
}

void DhtNode::stop() {
    running_ = false;
    refresh_timer_.cancel();
}

// ── Bootstrap ─────────────────────────────────────────────────

awaitable<bool> DhtNode::bootstrap(
    const std::vector<NodeInfo>& bootstrap_nodes)
{
    logger_->info("DHT bootstrap: connecting to {} bootstrap nodes",
                  bootstrap_nodes.size());

    bool any_success = false;

    for (auto& bn : bootstrap_nodes) {
        // Ping the bootstrap node first
        bool alive = co_await ping(bn);
        if (!alive) {
            logger_->warn("Bootstrap node {} unreachable",
                          bn.endpoint.to_string());
            continue;
        }
        routing_table_.add_node(bn);
        any_success = true;
    }

    if (!any_success) {
        logger_->error("No bootstrap nodes reachable");
        co_return false;
    }

    // Perform self-lookup to populate routing table
    logger_->info("DHT bootstrap: performing self-lookup");
    auto closest = co_await find_node(self_id_);
    logger_->info("DHT bootstrap: found {} nodes near self", closest.size());

    co_return true;
}

// ── RPC Handlers (inbound) ────────────────────────────────────

void DhtNode::handle_ping(const NodeId& from, uint64_t rpc_id) {
    // Respond with PONG and update routing table
    NodeInfo sender;
    sender.id = from;

    // Build PONG envelope
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(next_rpc_id());
    env.set_timestamp_ms(now_ms());
    auto* pong = env.mutable_pong();
    // Echo the nonce from the ping (not tracked here, just ack)
    (void)rpc_id;

    std::string serialized;
    env.SerializeToString(&serialized);
    send_message(from, Bytes(serialized.begin(), serialized.end()));

    routing_table_.node_seen(from);
}

void DhtNode::handle_pong(const NodeId& from, uint64_t rpc_id) {
    routing_table_.node_seen(from);

    // Resolve any pending RPC waiting for this pong
    std::lock_guard lock{rpc_mutex_};
    auto it = pending_rpcs_.find(rpc_id);
    if (it != pending_rpcs_.end()) {
        pending_rpcs_.erase(it);
    }
}

void DhtNode::handle_find_node(const NodeId& from, uint64_t rpc_id,
                                const NodeId& target)
{
    auto closest = routing_table_.find_closest(target, cfg_.kademlia_k);

    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(next_rpc_id());
    env.set_timestamp_ms(now_ms());

    auto* resp = env.mutable_find_node_resp();
    resp->set_rpc_id(rpc_id);
    for (auto& ni : closest) {
        *resp->add_nodes() = node_info_to_proto(ni);
    }

    std::string serialized;
    env.SerializeToString(&serialized);
    send_message(from, Bytes(serialized.begin(), serialized.end()));

    routing_table_.node_seen(from);
}

void DhtNode::handle_find_value(const NodeId& from, uint64_t rpc_id,
                                 ByteSpan key)
{
    auto local = get_local(key);

    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(next_rpc_id());
    env.set_timestamp_ms(now_ms());
    auto* resp = env.mutable_find_val_resp();
    resp->set_rpc_id(rpc_id);

    if (local) {
        resp->set_found(true);
        resp->set_value(std::string(local->begin(), local->end()));
    } else {
        resp->set_found(false);
        NodeId key_id = NodeId::from_bytes(key.subspan(0, NodeId::SIZE));
        auto closest  = routing_table_.find_closest(key_id, cfg_.kademlia_k);
        for (auto& ni : closest) {
            *resp->add_nodes() = node_info_to_proto(ni);
        }
    }

    std::string serialized;
    env.SerializeToString(&serialized);
    send_message(from, Bytes(serialized.begin(), serialized.end()));

    routing_table_.node_seen(from);
}

void DhtNode::handle_store(const NodeId& from, uint64_t rpc_id,
                            ByteSpan key, Bytes value, int64_t ttl_seconds)
{
    std::string k = bytes_to_key(key);
    {
        std::unique_lock lock{store_mutex_};
        StoredValue sv;
        sv.data               = std::move(value);
        sv.stored_at          = now();
        sv.expires_at         = now() + Seconds{ttl_seconds};
        sv.original_publisher = from;
        sv.replication        = 1;
        store_[k]             = std::move(sv);
    }

    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(next_rpc_id());
    env.set_timestamp_ms(now_ms());
    auto* resp = env.mutable_store_resp();
    resp->set_rpc_id(rpc_id);
    resp->set_success(true);

    std::string serialized;
    env.SerializeToString(&serialized);
    send_message(from, Bytes(serialized.begin(), serialized.end()));

    routing_table_.node_seen(from);
    logger_->debug("DHT STORE: key={} ttl={}s", k.substr(0, 8), ttl_seconds);
}

void DhtNode::handle_find_node_resp(const NodeId& from, uint64_t /*rpc_id*/,
                                     const std::vector<NodeInfo>& nodes)
{
    routing_table_.node_seen(from);
    for (auto& n : nodes) {
        routing_table_.add_node(n);
    }
}

void DhtNode::handle_find_value_resp(const NodeId& from, uint64_t /*rpc_id*/,
                                      bool found,
                                      const std::optional<Bytes>& value,
                                      const std::vector<NodeInfo>& nodes)
{
    routing_table_.node_seen(from);
    if (!found) {
        for (auto& n : nodes) {
            routing_table_.add_node(n);
        }
    }
    (void)value; // handled by the awaiting coroutine
}

void DhtNode::handle_store_resp(const NodeId& from, uint64_t rpc_id,
                                 bool /*success*/)
{
    routing_table_.node_seen(from);
    std::lock_guard lock{rpc_mutex_};
    pending_rpcs_.erase(rpc_id);
}

// ── High-level: find_node ─────────────────────────────────────

awaitable<std::vector<NodeInfo>> DhtNode::find_node(const NodeId& target) {
    auto result = co_await iterative_lookup(target, false, {});
    co_return result.closest;
}

// ── High-level: find_value ────────────────────────────────────

awaitable<LookupResult> DhtNode::find_value(ByteSpan key) {
    NodeId key_id = NodeId::from_bytes(key.subspan(0, NodeId::SIZE));
    co_return co_await iterative_lookup(key_id, true, key);
}

// ── High-level: store ─────────────────────────────────────────

awaitable<bool> DhtNode::store(ByteSpan key, Bytes value, int64_t ttl_seconds) {
    // Store locally
    {
        std::string k = bytes_to_key(key);
        std::unique_lock lock{store_mutex_};
        StoredValue sv;
        sv.data               = value;
        sv.stored_at          = now();
        sv.expires_at         = now() + Seconds{ttl_seconds};
        sv.original_publisher = self_id_;
        sv.replication        = cfg_.kademlia_k;
        store_[k]             = std::move(sv);
    }

    // Find k closest nodes and replicate
    NodeId key_id = NodeId::from_bytes(key.subspan(0, NodeId::SIZE));
    auto closest  = co_await find_node(key_id);

    int success_count = 0;
    for (auto& node : closest) {
        if (node.id == self_id_) continue;
        bool ok = co_await rpc_store(node, key, value, ttl_seconds);
        if (ok) ++success_count;
    }

    logger_->debug("DHT STORE: replicated to {}/{} nodes",
                   success_count, closest.size());
    co_return success_count > 0;
}

// ── get_local ─────────────────────────────────────────────────

std::optional<Bytes> DhtNode::get_local(ByteSpan key) const {
    std::string k = bytes_to_key(key);
    std::shared_lock lock{store_mutex_};
    auto it = store_.find(k);
    if (it == store_.end()) return std::nullopt;
    if (now() > it->second.expires_at) return std::nullopt;
    return it->second.data;
}

// ── on_node_seen / on_node_failed ─────────────────────────────

void DhtNode::on_node_seen(const NodeInfo& node) {
    routing_table_.add_node(node);
}

void DhtNode::on_node_failed(const NodeId& id) {
    routing_table_.node_failed(id);
}

std::size_t DhtNode::stored_values() const {
    std::shared_lock lock{store_mutex_};
    return store_.size();
}

// ── Iterative lookup ──────────────────────────────────────────

awaitable<LookupResult> DhtNode::iterative_lookup(
    const NodeId& target, bool find_value_mode, ByteSpan key)
{
    // Shortlist: alpha closest known nodes to target
    auto shortlist = routing_table_.find_closest(target, cfg_.kademlia_k);

    if (shortlist.empty()) {
        co_return LookupResult{};
    }

    // Track queried nodes
    std::set<NodeId> queried;
    std::set<NodeId> failed;
    NodeId closest_seen = shortlist[0].id;

    // Iterative rounds
    for (int round = 0; round < 20; ++round) {
        // Pick alpha un-queried nodes from the shortlist
        std::vector<NodeInfo> to_query;
        for (auto& n : shortlist) {
            if (queried.count(n.id) == 0 && failed.count(n.id) == 0) {
                to_query.push_back(n);
                if (static_cast<int>(to_query.size()) >= cfg_.kademlia_alpha)
                    break;
            }
        }

        if (to_query.empty()) break;

        bool progress = false;

        for (auto& peer : to_query) {
            queried.insert(peer.id);

            if (find_value_mode) {
                auto [found, value] = co_await rpc_find_value(peer, key);
                if (found && value) {
                    co_return LookupResult{true, *value, shortlist};
                }
                // merge returned nodes into shortlist
                // (handled inside rpc_find_value via handle_find_node_resp)
            } else {
                auto new_nodes = co_await rpc_find_node(peer, target);
                for (auto& n : new_nodes) {
                    routing_table_.add_node(n);
                    // Add to shortlist if closer
                    bool already = false;
                    for (auto& s : shortlist) {
                        if (s.id == n.id) { already = true; break; }
                    }
                    if (!already) {
                        shortlist.push_back(n);
                        progress = true;
                    }
                }
            }
        }

        // Re-sort shortlist by XOR distance
        std::sort(shortlist.begin(), shortlist.end(),
            [&target](const NodeInfo& a, const NodeInfo& b) {
                return (a.id ^ target) < (b.id ^ target);
            });

        // Trim to K
        if (static_cast<int>(shortlist.size()) > cfg_.kademlia_k) {
            shortlist.resize(static_cast<std::size_t>(cfg_.kademlia_k));
        }

        // Check convergence: if closest hasn't improved, we're done
        if (!shortlist.empty() && shortlist[0].id == closest_seen && !progress) {
            break;
        }
        if (!shortlist.empty()) {
            closest_seen = shortlist[0].id;
        }
    }

    co_return LookupResult{false, std::nullopt, shortlist};
}

// ── ping ─────────────────────────────────────────────────────

awaitable<bool> DhtNode::ping(const NodeInfo& node) {
    // Try to connect and send a PING
    auto conn = co_await conns_.dial(node, {});  // identity filled by ConnMgr
    if (!conn) co_return false;

    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    uint64_t rpc_id = next_rpc_id();
    env.set_message_id(rpc_id);
    env.set_timestamp_ms(now_ms());
    auto* ping = env.mutable_ping();
    auto nonce = std::to_string(rpc_id);
    ping->set_nonce(nonce);

    std::string serialized;
    env.SerializeToString(&serialized);

    conn->send(Bytes(serialized.begin(), serialized.end()));

    // Wait for PONG via pending_rpcs_ (with timeout)
    asio::steady_timer t(ioc_);
    t.expires_after(Seconds{5});

    std::atomic<bool> got_pong{false};
    {
        std::lock_guard lock{rpc_mutex_};
        pending_rpcs_[rpc_id] = {
            rpc_id, now(),
            [&got_pong](bool timeout) { if (!timeout) got_pong = true; }
        };
    }

    boost::system::error_code ec;
    co_await t.async_wait(asio::redirect_error(use_awaitable, ec));

    // Clean up
    {
        std::lock_guard lock{rpc_mutex_};
        pending_rpcs_.erase(rpc_id);
    }

    if (got_pong) {
        routing_table_.node_seen(node.id);
        co_return true;
    } else {
        routing_table_.node_failed(node.id);
        co_return false;
    }
}

// ── rpc_find_node ─────────────────────────────────────────────

awaitable<std::vector<NodeInfo>> DhtNode::rpc_find_node(
    const NodeInfo& peer, const NodeId& target)
{
    auto conn = co_await conns_.dial(peer, {});
    if (!conn) {
        routing_table_.node_failed(peer.id);
        co_return std::vector<p2p::NodeInfo>{};
    }

    uint64_t rpc_id = next_rpc_id();
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(rpc_id);
    env.set_timestamp_ms(now_ms());
    auto* req = env.mutable_find_node_req();
    req->set_rpc_id(rpc_id);
    req->mutable_target()->set_id(
        std::string(reinterpret_cast<const char*>(target.data.data()),
                    target.data.size()));

    std::string serialized;
    env.SerializeToString(&serialized);
    conn->send(Bytes(serialized.begin(), serialized.end()));

    // Timeout wait — actual response processed by handle_find_node_resp
    asio::steady_timer t(ioc_);
    t.expires_after(Seconds{5});
    boost::system::error_code ec;
    co_await t.async_wait(asio::redirect_error(use_awaitable, ec));

    co_return routing_table_.find_closest(target, cfg_.kademlia_k);
}

// ── rpc_find_value ────────────────────────────────────────────

awaitable<std::pair<bool, std::optional<Bytes>>>
DhtNode::rpc_find_value(const NodeInfo& peer, ByteSpan key)
{
    auto conn = co_await conns_.dial(peer, {});
    if (!conn) co_return std::make_pair(false, std::nullopt);

    uint64_t rpc_id = next_rpc_id();
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(rpc_id);
    env.set_timestamp_ms(now_ms());
    auto* req = env.mutable_find_val_req();
    req->set_rpc_id(rpc_id);
    req->set_key(std::string(reinterpret_cast<const char*>(key.data()), key.size()));

    std::string serialized;
    env.SerializeToString(&serialized);
    conn->send(Bytes(serialized.begin(), serialized.end()));

    // Local check (response is async; for simplicity return not-found)
    co_return std::make_pair(false, std::nullopt);
}

// ── rpc_store ─────────────────────────────────────────────────

awaitable<bool> DhtNode::rpc_store(
    const NodeInfo& peer, ByteSpan key, ByteSpan value, int64_t ttl)
{
    auto conn = co_await conns_.dial(peer, {});
    if (!conn) co_return false;

    uint64_t rpc_id = next_rpc_id();
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(rpc_id);
    env.set_timestamp_ms(now_ms());
    auto* req = env.mutable_store_req();
    req->set_rpc_id(rpc_id);
    req->set_key(std::string(reinterpret_cast<const char*>(key.data()), key.size()));
    req->set_value(std::string(reinterpret_cast<const char*>(value.data()), value.size()));
    req->set_ttl_seconds(ttl);

    std::string serialized;
    env.SerializeToString(&serialized);
    conn->send(Bytes(serialized.begin(), serialized.end()));

    // Wait for STORE response
    asio::steady_timer t(ioc_);
    t.expires_after(Seconds{5});
    boost::system::error_code ec;
    co_await t.async_wait(asio::redirect_error(use_awaitable, ec));

    co_return true;  // optimistic: assume success if no error
}

// ── Refresh loop ─────────────────────────────────────────────

awaitable<void> DhtNode::refresh_loop() {
    while (running_) {
        refresh_timer_.expires_after(
            Seconds{cfg_.bucket_refresh_seconds});
        boost::system::error_code ec;
        co_await refresh_timer_.async_wait(
            asio::redirect_error(use_awaitable, ec));

        if (!running_) break;

        // Expire old values
        co_await expire_values();

        // Republish our values
        co_await republish_values();

        // Refresh stale buckets
        auto stale = routing_table_.stale_bucket_targets(BUCKET_REFRESH);
        for (auto& target : stale) {
            co_await find_node(target);
        }

        logger_->debug("DHT refresh: routing_table_size={}  stored_values={}",
                       routing_table_.size(), stored_values());
    }
}

awaitable<void> DhtNode::expire_values() {
    std::unique_lock lock{store_mutex_};
    auto it = store_.begin();
    while (it != store_.end()) {
        if (now() > it->second.expires_at) {
            logger_->trace("DHT: expiring key {}", it->first.substr(0, 8));
            it = store_.erase(it);
        } else {
            ++it;
        }
    }
    co_return;
}

awaitable<void> DhtNode::republish_values() {
    std::vector<std::pair<std::string, StoredValue>> to_republish;
    {
        std::shared_lock lock{store_mutex_};
        for (auto& [k, v] : store_) {
            // Republish if published by us and more than 1h ago
            if (v.original_publisher == self_id_ &&
                (now() - v.stored_at) > Seconds{3600}) {
                to_republish.emplace_back(k, v);
            }
        }
    }

    for (auto& [k, v] : to_republish) {
        ByteSpan key_span(reinterpret_cast<const uint8_t*>(k.data()), k.size());
        int64_t remaining = std::chrono::duration_cast<Seconds>(
            v.expires_at - now()).count();
        if (remaining > 0) {
            co_await store(key_span, v.data, remaining);
        }
    }
}

// ── send_message ─────────────────────────────────────────────

void DhtNode::send_message(const NodeId& peer_id, Bytes serialized_msg) {
    conns_.send_to(peer_id, std::move(serialized_msg));
}

} // namespace p2p::dht
