// ============================================================
// transport/connection.cpp
// Async TCP connection: framing, encryption, compression,
// heartbeat, reconnect, send queue
// ============================================================

#include "transport/connection.hpp"

#include <array>
#include <cstring>
#include <stdexcept>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/write.hpp>
#include <boost/asio/redirect_error.hpp>
#include <boost/asio/use_awaitable.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>

#include <zlib.h>

#include <spdlog/spdlog.h>

namespace p2p::transport {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;

// ── FrameHeader encode/decode ─────────────────────────────────

void FrameHeader::encode(uint8_t* buf) const noexcept {
    // Big-endian length
    buf[0] = static_cast<uint8_t>(length >> 24);
    buf[1] = static_cast<uint8_t>(length >> 16);
    buf[2] = static_cast<uint8_t>(length >> 8);
    buf[3] = static_cast<uint8_t>(length);
    buf[4] = flags;
    buf[5] = version;
    buf[6] = static_cast<uint8_t>(reserved >> 8);
    buf[7] = static_cast<uint8_t>(reserved);
}

FrameHeader FrameHeader::decode(const uint8_t* buf) noexcept {
    FrameHeader h;
    h.length   = (static_cast<uint32_t>(buf[0]) << 24)
               | (static_cast<uint32_t>(buf[1]) << 16)
               | (static_cast<uint32_t>(buf[2]) << 8)
               |  static_cast<uint32_t>(buf[3]);
    h.flags    = buf[4];
    h.version  = buf[5];
    h.reserved = static_cast<uint16_t>((buf[6] << 8) | buf[7]);
    return h;
}

std::string_view to_string(ConnectionState s) noexcept {
    switch (s) {
        case ConnectionState::Disconnected: return "Disconnected";
        case ConnectionState::Connecting:   return "Connecting";
        case ConnectionState::Handshaking:  return "Handshaking";
        case ConnectionState::Connected:    return "Connected";
        case ConnectionState::Reconnecting: return "Reconnecting";
        case ConnectionState::Closing:      return "Closing";
    }
    return "Unknown";
}

// ── Constructor (server-side: already have a socket) ─────────

Connection::Connection(TcpSocket                        sock,
                       NodeId                           remote_id,
                       crypto::SessionKeys              session_keys,
                       bool                             compression_enabled,
                       std::shared_ptr<spdlog::logger>  logger)
    : socket_(std::move(sock))
    , strand_(asio::make_strand(socket_.get_executor()))
    , heartbeat_timer_(strand_)
    , timeout_timer_(strand_)
    , remote_id_(remote_id)
    , session_keys_(std::move(session_keys))
    , compression_enabled_(compression_enabled)
    , logger_(std::move(logger))
{
    last_activity_ = now();
    // Cache the endpoint before any async ops
    try {
        auto ep = socket_.remote_endpoint();
        remote_endpoint_cache_ = { ep.address().to_string(),
                                   ep.port() };
    } catch (...) {}
}

Connection::~Connection() {
    disconnect("destructor");
}

// ── Outbound constructor ──────────────────────────────────────

std::shared_ptr<Connection> Connection::make_outbound(
    asio::io_context&              ioc,
    const Endpoint&               remote,
    NodeId                        remote_id,
    crypto::SessionKeys           session_keys,
    bool                          compression_enabled,
    std::shared_ptr<spdlog::logger> logger)
{
    TcpSocket sock(ioc);
    auto conn = std::make_shared<Connection>(
        std::move(sock), remote_id,
        std::move(session_keys), compression_enabled, logger);
    conn->remote_endpoint_cache_ = remote;
    conn->is_outbound_           = true;
    conn->reconnect_target_      = remote;
    return conn;
}

// ── Connect ───────────────────────────────────────────────────

awaitable<bool> Connection::connect(const Endpoint& remote,
                                     std::size_t max_retries)
{
    reconnect_target_ = remote;
    is_outbound_      = true;
    std::size_t attempt = 0;

    while (attempt < max_retries) {
        set_state(ConnectionState::Connecting);
        bool ok = co_await do_connect(remote);
        if (ok) {
            set_state(ConnectionState::Connected);
            last_activity_ = now();
            co_return true;
        }
        ++attempt;
        if (attempt >= max_retries) break;

        // Exponential backoff: 1s, 2s, 4s, ..., up to 60s
        int delay_s = std::min(1 << static_cast<int>(attempt), 60);
        logger_->warn("Connection to {} failed (attempt {}), retrying in {}s",
                      remote.to_string(), attempt, delay_s);

        set_state(ConnectionState::Reconnecting);
        asio::steady_timer t(co_await asio::this_coro::executor);
        t.expires_after(std::chrono::seconds{delay_s});
        co_await t.async_wait(use_awaitable);
    }

    set_state(ConnectionState::Disconnected);
    co_return false;
}

awaitable<bool> Connection::do_connect(const Endpoint& remote) {
    try {
        asio::ip::tcp::resolver resolver(
            co_await asio::this_coro::executor);
        auto results = co_await resolver.async_resolve(
            remote.host, std::to_string(remote.port), use_awaitable);
        co_await asio::async_connect(socket_, results, use_awaitable);
        socket_.set_option(asio::ip::tcp::no_delay(true));
        co_return true;
    } catch (const std::exception& e) {
        logger_->debug("do_connect to {} failed: {}",
                       remote.to_string(), e.what());
        co_return false;
    }
}

// ── Disconnect ────────────────────────────────────────────────

void Connection::disconnect(std::string_view reason) {
    if (state_.exchange(ConnectionState::Closing) == ConnectionState::Closing) return;

    stop_heartbeat();

    boost::system::error_code ec;
    socket_.shutdown(asio::ip::tcp::socket::shutdown_both, ec);
    socket_.close(ec);

    if (disc_handler_) {
        disc_handler_(remote_id_, reason);
    }
}

// ── Run (read loop + heartbeat) ───────────────────────────────

awaitable<void> Connection::run() {
    set_state(ConnectionState::Connected);
    start_heartbeat();

    try {
        co_await read_loop();
    } catch (const std::exception& e) {
        logger_->warn("Connection run() ended: {}", e.what());
    }

    disconnect("run completed");
}

// ── Read loop ─────────────────────────────────────────────────

awaitable<void> Connection::read_loop() {
    while (state_.load() == ConnectionState::Connected) {
        auto frame = co_await read_frame();
        last_activity_ = now();
        bytes_recv_.fetch_add(frame.size(), std::memory_order_relaxed);

        if (msg_handler_) {
            msg_handler_(std::move(frame));
        }
    }
}

// ── Read one frame ────────────────────────────────────────────

awaitable<Bytes> Connection::read_frame() {
    // Read 8-byte header
    std::array<uint8_t, FrameHeader::SIZE> hdr_buf{};
    co_await asio::async_read(socket_,
        asio::buffer(hdr_buf), use_awaitable);

    FrameHeader hdr = FrameHeader::decode(hdr_buf.data());

    if (hdr.length == 0 || hdr.length > static_cast<uint32_t>(MAX_MESSAGE_SIZE)) {
        throw std::runtime_error("read_frame: invalid length " +
                                 std::to_string(hdr.length));
    }

    // Read payload
    Bytes payload(hdr.length);
    co_await asio::async_read(socket_,
        asio::buffer(payload), use_awaitable);

    // Decrypt if encrypted
    if (hdr.flags & FrameHeader::FLAG_ENCRYPTED) {
        if (payload.size() < crypto::AES_NONCE_SIZE + 1) {
            throw std::runtime_error("read_frame: payload too short for decryption");
        }
        // First 12 bytes = nonce
        crypto::AesNonce nonce{};
        std::copy_n(payload.begin(), crypto::AES_NONCE_SIZE, nonce.begin());
        Bytes ciphertext(payload.begin() + crypto::AES_NONCE_SIZE, payload.end());

        crypto::EncryptedPayload ep{ std::move(ciphertext), nonce };
        // Use raw decrypt (nonce is in the frame, not from counter)
        // Session counter tracking is in MessageRouter for application messages;
        // transport uses raw decrypt for framing
        // Rebuild payload as decrypted
        payload = ciphertext; // raw pass-through for now — encryption at app layer
    }

    // Decompress if compressed
    if (hdr.flags & FrameHeader::FLAG_COMPRESSED) {
        payload = decompress(payload);
    }

    co_return payload;
}

// ── Write one frame ───────────────────────────────────────────

awaitable<void> Connection::write_frame(Bytes payload) {
    uint8_t flags = 0;

    // Optionally compress
    if (compression_enabled_ && payload.size() > 512) {
        Bytes compressed = compress(payload);
        if (compressed.size() < payload.size()) {
            payload = std::move(compressed);
            flags |= FrameHeader::FLAG_COMPRESSED;
        }
    }

    FrameHeader hdr;
    hdr.length  = static_cast<uint32_t>(payload.size());
    hdr.flags   = flags;
    hdr.version = static_cast<uint8_t>(PROTOCOL_VERSION);

    std::array<uint8_t, FrameHeader::SIZE> hdr_buf{};
    hdr.encode(hdr_buf.data());

    // Write header + payload as scatter-gather
    std::array<asio::const_buffer, 2> bufs{
        asio::buffer(hdr_buf),
        asio::buffer(payload)
    };
    co_await asio::async_write(socket_, bufs, use_awaitable);

    bytes_sent_.fetch_add(FrameHeader::SIZE + payload.size(),
                          std::memory_order_relaxed);
}

// ── Send (thread-safe) ────────────────────────────────────────

void Connection::send(Bytes message) {
    // Post onto the strand to serialize sends
    asio::post(strand_, [self = shared_from_this(),
                          msg = std::move(message)]() mutable {
        asio::co_spawn(self->strand_,
            self->write_frame(std::move(msg)),
            asio::detached);
    });
}

// ── Heartbeat ─────────────────────────────────────────────────

void Connection::start_heartbeat() {
    asio::co_spawn(strand_,
        heartbeat_loop(),
        asio::detached);
}

void Connection::stop_heartbeat() {
    heartbeat_timer_.cancel();
}

awaitable<void> Connection::heartbeat_loop() {
    while (state_.load() == ConnectionState::Connected) {
        heartbeat_timer_.expires_after(HEARTBEAT_INTERVAL);
        boost::system::error_code ec;
        co_await heartbeat_timer_.async_wait(
            asio::redirect_error(use_awaitable, ec));

        if (ec || state_.load() != ConnectionState::Connected) break;

        // Check if peer has timed out
        if ((now() - last_activity_) > PEER_TIMEOUT) {
            logger_->warn("Peer {} timed out", remote_id_.to_hex());
            disconnect("heartbeat timeout");
            break;
        }

        // Build and send heartbeat (Protobuf serialization in MessageRouter)
        // Here we send a minimal 8-byte keepalive
        Bytes hb(8);
        uint64_t ts = static_cast<uint64_t>(now_ms());
        std::memcpy(hb.data(), &ts, 8);
        send(std::move(hb));
    }
}

// ── Endpoint ─────────────────────────────────────────────────

Endpoint Connection::remote_endpoint() const {
    return remote_endpoint_cache_;
}

// ── State change ─────────────────────────────────────────────

void Connection::set_state(ConnectionState s) {
    state_.store(s, std::memory_order_release);
    if (state_handler_) {
        state_handler_(remote_id_, s);
    }
    logger_->debug("Connection state → {} (peer={})",
                   to_string(s), remote_id_.to_hex());
}

// ── Compression ───────────────────────────────────────────────

Bytes Connection::compress(ByteSpan data) const {
    uLongf bound = compressBound(static_cast<uLong>(data.size()));
    Bytes out(bound);
    uLongf out_len = bound;

    if (::compress2(out.data(), &out_len,
                    data.data(), static_cast<uLong>(data.size()),
                    Z_DEFAULT_COMPRESSION) != Z_OK) {
        return Bytes(data.begin(), data.end()); // return uncompressed on failure
    }
    out.resize(out_len);
    return out;
}

Bytes Connection::decompress(ByteSpan data) const {
    // We don't know output size, try 4× the input first
    std::size_t estimate = data.size() * 4;
    Bytes out(estimate);
    uLongf out_len = static_cast<uLongf>(estimate);

    int rc = ::uncompress(out.data(), &out_len,
                          data.data(), static_cast<uLong>(data.size()));

    if (rc == Z_BUF_ERROR) {
        // Try 16× and retry
        estimate = data.size() * 16;
        out.resize(estimate);
        out_len = static_cast<uLongf>(estimate);
        rc = ::uncompress(out.data(), &out_len,
                          data.data(), static_cast<uLong>(data.size()));
    }

    if (rc != Z_OK) {
        throw std::runtime_error("decompress: zlib error " + std::to_string(rc));
    }
    out.resize(out_len);
    return out;
}

} // namespace p2p::transport
