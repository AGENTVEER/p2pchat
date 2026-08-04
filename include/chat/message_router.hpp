#pragma once

// ============================================================
// chat/message_router.hpp
// Routes outgoing messages to the correct peer(s).
//
// For private chat: looks up recipient in routing table,
//   tries direct TCP connection, falls back to DHT relay.
// For group chat: fans out to all group members.
//
// Features:
//   - Delivery ACK tracking
//   - Retry queue with exponential backoff
//   - Deduplication (message_id set)
//   - Message ordering via sequence numbers
//   - Offline storage via DHT (best-effort)
// ============================================================

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/steady_timer.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/types.hpp"
#include "common/config.hpp"
#include "crypto/crypto_manager.hpp"

namespace p2p::transport { class ConnectionManager; }
namespace p2p::dht        { class DhtNode; }
namespace p2p::storage    { class Database; }

namespace p2p::chat {

// ── Outbound message queued for delivery ──────────────────────
struct OutboundMessage {
    std::string   message_id;
    NodeId        recipient_id;
    Bytes         serialized_envelope;  // already encrypted+signed
    int           attempts{0};
    TimePoint     next_retry{};
    TimePoint     created_at{};
};

// ── Inbound message callback ──────────────────────────────────
using OnPrivateMessage = std::function<void(
    NodeId from,
    std::string message_id,
    std::string plaintext,
    int64_t     sent_at_ms)>;

using OnGroupMessage = std::function<void(
    std::string group_id,
    NodeId from,
    std::string message_id,
    std::string plaintext,
    int64_t     sent_at_ms)>;

using OnTypingIndicator = std::function<void(NodeId from, bool is_typing)>;
using OnPresenceUpdate  = std::function<void(NodeId from, PresenceStatus status)>;
using OnDeliveryStatus  = std::function<void(std::string msg_id, DeliveryStatus status)>;

class MessageRouter {
public:
    MessageRouter(boost::asio::io_context&      ioc,
                  transport::ConnectionManager& conns,
                  dht::DhtNode&                dht,
                  crypto::CryptoManager&       crypto,
                  storage::Database&           db,
                  const Config&                cfg,
                  std::shared_ptr<spdlog::logger> logger);
    ~MessageRouter();

    // ── Lifecycle ─────────────────────────────────────────────
    void start();
    void stop();

    // ── Send private message ──────────────────────────────────
    boost::asio::awaitable<std::string> send_private(
        const NodeId&        recipient,
        const crypto::Ed25519PubKey& recipient_pk,
        std::string_view     plaintext);

    // ── Send group message ────────────────────────────────────
    boost::asio::awaitable<std::string> send_group(
        const std::string&   group_id,
        std::string_view     plaintext);

    // ── Receive (called by ConnectionManager dispatcher) ──────
    void on_raw_message(const NodeId& from, Bytes raw);

    // ── Presence ─────────────────────────────────────────────
    boost::asio::awaitable<void> broadcast_presence(PresenceStatus status);
    boost::asio::awaitable<void> send_typing(const NodeId& to, bool is_typing);
    boost::asio::awaitable<void> send_read_receipt(const NodeId& to,
                                                    const std::string& msg_id);

    // ── Callbacks ─────────────────────────────────────────────
    void on_private_message(OnPrivateMessage cb)  { on_private_  = std::move(cb); }
    void on_group_message  (OnGroupMessage cb)     { on_group_    = std::move(cb); }
    void on_typing         (OnTypingIndicator cb)  { on_typing_   = std::move(cb); }
    void on_presence       (OnPresenceUpdate cb)   { on_presence_ = std::move(cb); }
    void on_delivery_status(OnDeliveryStatus cb)   { on_delivery_ = std::move(cb); }

private:
    boost::asio::awaitable<void> retry_loop();

    Bytes build_private_envelope(const NodeId& recipient,
                                 const crypto::Ed25519PubKey& recipient_pk,
                                 std::string_view plaintext,
                                 const std::string& message_id);

    void dispatch_inbound(const NodeId& from, Bytes raw);
    void handle_ack(const NodeId& from, const std::string& message_id,
                    DeliveryStatus status);

    bool is_duplicate(const std::string& message_id);

    boost::asio::io_context&        ioc_;
    transport::ConnectionManager&   conns_;
    dht::DhtNode&                   dht_;
    crypto::CryptoManager&          crypto_;
    storage::Database&              db_;
    const Config&                   cfg_;
    std::shared_ptr<spdlog::logger> logger_;

    // Session keys per peer (cached after first handshake)
    std::mutex                           sessions_mutex_;
    std::unordered_map<NodeId,
        crypto::SessionKeys, NodeIdHash> sessions_;

    // Outbound retry queue
    std::mutex                      retry_mutex_;
    std::vector<OutboundMessage>    retry_queue_;
    boost::asio::steady_timer       retry_timer_;

    // Deduplication set (recent message IDs)
    std::mutex                      dedup_mutex_;
    std::unordered_set<std::string> seen_ids_;

    // Group key cache
    std::mutex                          groups_mutex_;
    std::unordered_map<std::string,
        crypto::AesKey>                 group_keys_;

    // Callbacks
    OnPrivateMessage  on_private_;
    OnGroupMessage    on_group_;
    OnTypingIndicator on_typing_;
    OnPresenceUpdate  on_presence_;
    OnDeliveryStatus  on_delivery_;

    std::atomic<bool> running_{false};

    // Sequence counters per conversation
    std::mutex                       seq_mutex_;
    std::unordered_map<std::string, uint32_t> seq_counters_;
};

} // namespace p2p::chat
