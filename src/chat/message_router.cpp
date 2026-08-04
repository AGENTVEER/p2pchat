// ============================================================
// chat/message_router.cpp
// Chat message routing, retry queue, deduplication, presence, typing
// ============================================================

#include "chat/message_router.hpp"

#include <chrono>
#include <random>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/redirect_error.hpp>

#include "transport/connection_manager.hpp"
#include "dht/dht_node.hpp"
#include "storage/database.hpp"
#include "p2p.pb.h"

namespace p2p::chat {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;

static std::string generate_uuid() {
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    static std::uniform_int_distribution<uint64_t> dist;

    uint64_t ab = dist(gen);
    uint64_t cd = dist(gen);

    // Set UUID v4 variant/version bits
    ab = (ab & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
    cd = (cd & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;

    char buf[37];
    std::snprintf(buf, sizeof(buf),
        "%08x-%04x-%04x-%04x-%012llx",
        static_cast<uint32_t>(ab >> 32),
        static_cast<uint32_t>((ab >> 16) & 0xFFFF),
        static_cast<uint32_t>(ab & 0xFFFF),
        static_cast<uint32_t>(cd >> 48),
        static_cast<unsigned long long>(cd & 0xFFFFFFFFFFFFULL));
    return std::string(buf);
}

MessageRouter::MessageRouter(asio::io_context&      ioc,
                             transport::ConnectionManager& conns,
                             dht::DhtNode&                dht,
                             crypto::CryptoManager&       crypto,
                             storage::Database&           db,
                             const Config&                cfg,
                             std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , conns_(conns)
    , dht_(dht)
    , crypto_(crypto)
    , db_(db)
    , cfg_(cfg)
    , logger_(std::move(logger))
    , retry_timer_(ioc)
{
    conns_.on_message([this](NodeId from, Bytes msg) {
        dispatch_inbound(from, std::move(msg));
    });
}

MessageRouter::~MessageRouter() {
    stop();
}

void MessageRouter::start() {
    running_ = true;
    asio::co_spawn(ioc_, retry_loop(), asio::detached);
}

void MessageRouter::stop() {
    running_ = false;
    retry_timer_.cancel();
}

bool MessageRouter::is_duplicate(const std::string& message_id) {
    std::lock_guard lock{dedup_mutex_};
    if (seen_ids_.contains(message_id)) return true;
    seen_ids_.insert(message_id);
    if (seen_ids_.size() > 10000) {
        seen_ids_.clear();
    }
    return false;
}

// ── Private Message Sending ───────────────────────────────────

awaitable<std::string> MessageRouter::send_private(
    const NodeId& recipient,
    const crypto::Ed25519PubKey& recipient_pk,
    std::string_view plaintext)
{
    std::string msg_id = generate_uuid();
    Bytes raw_env = build_private_envelope(recipient, recipient_pk, plaintext, msg_id);

    // Save to local database
    storage::ChatRecord rec;
    rec.message_id      = msg_id;
    rec.conversation_id = recipient.to_hex();
    rec.is_outgoing     = true;
    rec.sent_at         = now();
    rec.status          = DeliveryStatus::Sent;
    rec.content_preview = std::string(plaintext);
    db_.insert_message(rec);

    // Attempt direct send
    bool sent = conns_.send_to(recipient, raw_env);
    if (!sent) {
        // Try dialing via DHT lookup
        auto nodes = co_await dht_.find_node(recipient);
        for (const auto& n : nodes) {
            if (n.id == recipient) {
                auto conn = co_await conns_.dial(n, {});
                if (conn) {
                    conn->send(raw_env);
                    sent = true;
                    break;
                }
            }
        }
    }

    if (!sent) {
        logger_->warn("Could not reach peer {} directly; queuing for retry", recipient.to_hex());
        std::lock_guard lock{retry_mutex_};
        OutboundMessage out;
        out.message_id           = msg_id;
        out.recipient_id         = recipient;
        out.serialized_envelope  = raw_env;
        out.attempts             = 1;
        out.next_retry           = now() + Seconds{2};
        out.created_at           = now();
        retry_queue_.push_back(std::move(out));
    }

    co_return msg_id;
}

Bytes MessageRouter::build_private_envelope(
    const NodeId& recipient,
    const crypto::Ed25519PubKey& recipient_pk,
    std::string_view plaintext,
    const std::string& message_id)
{
    p2p::proto::ChatMessageContent content;
    content.set_text(std::string(plaintext));
    std::string serialized_content;
    content.SerializeToString(&serialized_content);

    // Encrypt content (for raw transmission we encrypt raw content)
    crypto::AesKey key{};
    auto enc = crypto_.encrypt_raw(
        ByteSpan(reinterpret_cast<const uint8_t*>(serialized_content.data()), serialized_content.size()),
        key);

    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* chat = env.mutable_chat_msg();
    chat->set_message_id(message_id);
    chat->mutable_recipient_id()->set_id(
        std::string(reinterpret_cast<const char*>(recipient.data.data()), recipient.data.size()));
    chat->set_ciphertext(std::string(reinterpret_cast<const char*>(enc.ciphertext.data()), enc.ciphertext.size()));
    chat->set_nonce(std::string(reinterpret_cast<const char*>(enc.nonce.data()), enc.nonce.size()));
    chat->set_sent_at_ms(now_ms());

    std::string serialized;
    env.SerializeToString(&serialized);
    return Bytes(serialized.begin(), serialized.end());
}

// ── Group Message Sending ─────────────────────────────────────

awaitable<std::string> MessageRouter::send_group(
    const std::string& group_id,
    std::string_view plaintext)
{
    std::string msg_id = generate_uuid();
    auto group = db_.find_group(group_id);
    if (!group) {
        logger_->error("Group {} not found", group_id);
        co_return "";
    }

    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* gmsg = env.mutable_group_msg();
    gmsg->set_group_id(group_id);
    gmsg->set_message_id(msg_id);

    // Encrypt with group key
    crypto::AesKey gkey{};
    if (group->group_key.size() == crypto::AES_KEY_SIZE) {
        std::copy_n(group->group_key.begin(), crypto::AES_KEY_SIZE, gkey.begin());
    }
    auto enc = crypto_.encrypt_raw(
        ByteSpan(reinterpret_cast<const uint8_t*>(plaintext.data()), plaintext.size()),
        gkey);

    gmsg->set_ciphertext(std::string(reinterpret_cast<const char*>(enc.ciphertext.data()), enc.ciphertext.size()));
    gmsg->set_nonce(std::string(reinterpret_cast<const char*>(enc.nonce.data()), enc.nonce.size()));
    gmsg->set_sent_at_ms(now_ms());

    std::string serialized;
    env.SerializeToString(&serialized);
    Bytes payload(serialized.begin(), serialized.end());

    // Fan-out to all group members
    for (const auto& member : group->members) {
        if (member == dht_.self_id()) continue;
        conns_.send_to(member, payload);
    }

    co_return msg_id;
}

// ── Inbound Dispatcher ────────────────────────────────────────

void MessageRouter::dispatch_inbound(const NodeId& from, Bytes raw) {
    p2p::proto::Envelope env;
    if (!env.ParseFromArray(raw.data(), static_cast<int>(raw.size()))) {
        logger_->warn("Failed to parse inbound Envelope");
        return;
    }

    if (env.has_chat_msg()) {
        const auto& chat = env.chat_msg();
        if (is_duplicate(chat.message_id())) return;

        crypto::AesKey key{};
        crypto::EncryptedPayload ep;
        ep.ciphertext = Bytes(chat.ciphertext().begin(), chat.ciphertext().end());
        if (chat.nonce().size() == crypto::AES_NONCE_SIZE) {
            std::copy_n(chat.nonce().begin(), crypto::AES_NONCE_SIZE, ep.nonce.begin());
        }

        auto dec = crypto_.decrypt_raw(ep, key);
        std::string text = dec ? std::string(dec->begin(), dec->end()) : chat.ciphertext();

        storage::ChatRecord rec;
        rec.message_id      = chat.message_id();
        rec.conversation_id = from.to_hex();
        rec.is_outgoing     = false;
        rec.sent_at         = TimePoint{Ms{chat.sent_at_ms()}};
        rec.received_at     = now();
        rec.status          = DeliveryStatus::Delivered;
        rec.content_preview = text;
        db_.insert_message(rec);

        if (on_private_) {
            on_private_(from, chat.message_id(), text, chat.sent_at_ms());
        }

        // Send ACK
        asio::co_spawn(ioc_, send_read_receipt(from, chat.message_id()), asio::detached);
    }
    else if (env.has_group_msg()) {
        const auto& gmsg = env.group_msg();
        if (is_duplicate(gmsg.message_id())) return;

        auto group = db_.find_group(gmsg.group_id());
        std::string text = gmsg.ciphertext();
        if (group && group->group_key.size() == crypto::AES_KEY_SIZE) {
            crypto::AesKey gkey{};
            std::copy_n(group->group_key.begin(), crypto::AES_KEY_SIZE, gkey.begin());
            crypto::EncryptedPayload ep;
            ep.ciphertext = Bytes(gmsg.ciphertext().begin(), gmsg.ciphertext().end());
            if (gmsg.nonce().size() == crypto::AES_NONCE_SIZE) {
                std::copy_n(gmsg.nonce().begin(), crypto::AES_NONCE_SIZE, ep.nonce.begin());
            }
            auto dec = crypto_.decrypt_raw(ep, gkey);
            if (dec) text = std::string(dec->begin(), dec->end());
        }

        if (on_group_) {
            on_group_(gmsg.group_id(), from, gmsg.message_id(), text, gmsg.sent_at_ms());
        }
    }
    else if (env.has_ack()) {
        const auto& ack = env.ack();
        handle_ack(from, ack.message_id(), static_cast<DeliveryStatus>(ack.status()));
    }
    else if (env.has_typing()) {
        if (on_typing_) {
            on_typing_(from, env.typing().is_typing());
        }
    }
    else if (env.has_presence()) {
        if (on_presence_) {
            on_presence_(from, static_cast<PresenceStatus>(env.presence().status()));
        }
    }
}

void MessageRouter::handle_ack(const NodeId& /*from*/, const std::string& message_id, DeliveryStatus status) {
    db_.update_delivery_status(message_id, status);
    if (on_delivery_) {
        on_delivery_(message_id, status);
    }
}

// ── Presence & Aux Signaling ──────────────────────────────────

awaitable<void> MessageRouter::broadcast_presence(PresenceStatus status) {
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* pres = env.mutable_presence();
    pres->set_status(static_cast<p2p::proto::PresenceStatus>(status));
    pres->set_last_seen_ms(now_ms());

    std::string serialized;
    env.SerializeToString(&serialized);
    conns_.broadcast(Bytes(serialized.begin(), serialized.end()));
    co_return;
}

awaitable<void> MessageRouter::send_typing(const NodeId& to, bool is_typing) {
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* typ = env.mutable_typing();
    typ->set_is_typing(is_typing);

    std::string serialized;
    env.SerializeToString(&serialized);
    conns_.send_to(to, Bytes(serialized.begin(), serialized.end()));
    co_return;
}

awaitable<void> MessageRouter::send_read_receipt(const NodeId& to, const std::string& msg_id) {
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* ack = env.mutable_ack();
    ack->set_message_id(msg_id);
    ack->set_status(p2p::proto::DeliveryStatus::DELIVERED);

    std::string serialized;
    env.SerializeToString(&serialized);
    conns_.send_to(to, Bytes(serialized.begin(), serialized.end()));
    co_return;
}

// ── Outbound Retry Loop ───────────────────────────────────────

awaitable<void> MessageRouter::retry_loop() {
    while (running_) {
        retry_timer_.expires_after(Seconds{5});
        boost::system::error_code ec;
        co_await retry_timer_.async_wait(asio::redirect_error(use_awaitable, ec));
        if (!running_) break;

        std::vector<OutboundMessage> pending;
        {
            std::lock_guard lock{retry_mutex_};
            auto now_tp = now();
            auto it = retry_queue_.begin();
            while (it != retry_queue_.end()) {
                if (now_tp >= it->next_retry) {
                    pending.push_back(*it);
                    it = retry_queue_.erase(it);
                } else {
                    ++it;
                }
            }
        }

        for (auto& item : pending) {
            bool sent = conns_.send_to(item.recipient_id, item.serialized_envelope);
            if (!sent && item.attempts < 5) {
                item.attempts++;
                item.next_retry = now() + Seconds{1 << item.attempts};
                std::lock_guard lock{retry_mutex_};
                retry_queue_.push_back(item);
            }
        }
    }
    
    co_return;
}

} // namespace p2p::chat
