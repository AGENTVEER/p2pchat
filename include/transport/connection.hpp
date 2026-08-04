#pragma once

// ============================================================
// transport/connection.hpp
// Async TCP connection with:
//   - Length-prefixed binary framing
//   - AES-256-GCM encryption of all frames
//   - Heartbeat / keepalive
//   - Exponential backoff reconnect
//   - Version negotiation
//   - Compression (zlib deflate)
// ============================================================

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <queue>
#include <span>
#include <string>
#include <vector>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/strand.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/types.hpp"
#include "crypto/crypto_manager.hpp"

namespace p2p::transport {

// ── Wire frame header (8 bytes) ───────────────────────────────
//  [4 bytes: length][1 byte: flags][1 byte: version][2 bytes: reserved]
//
// flags bit 0: compressed
// flags bit 1: encrypted
// flags bit 2: last fragment

struct FrameHeader {
    uint32_t length{0};   // payload length after header
    uint8_t  flags{0};
    uint8_t  version{0};
    uint16_t reserved{0};

    static constexpr std::size_t SIZE = 8;

    static constexpr uint8_t FLAG_COMPRESSED = 0x01;
    static constexpr uint8_t FLAG_ENCRYPTED  = 0x02;
    static constexpr uint8_t FLAG_LAST_FRAG  = 0x04;

    void encode(uint8_t* buf) const noexcept;
    static FrameHeader decode(const uint8_t* buf) noexcept;
};

// ── Connection state ──────────────────────────────────────────
enum class ConnectionState : uint8_t {
    Disconnected = 0,
    Connecting   = 1,
    Handshaking  = 2,
    Connected    = 3,
    Reconnecting = 4,
    Closing      = 5
};

std::string_view to_string(ConnectionState s) noexcept;

// ── Callbacks ─────────────────────────────────────────────────
using MessageHandler      = std::function<void(Bytes)>;
using DisconnectHandler   = std::function<void(NodeId, std::string_view reason)>;
using StateChangeHandler  = std::function<void(NodeId, ConnectionState)>;

// ── Connection ────────────────────────────────────────────────
class Connection : public std::enable_shared_from_this<Connection> {
public:
    using TcpSocket = boost::asio::ip::tcp::socket;
    using Strand    = boost::asio::strand<boost::asio::any_io_executor>;
    using Timer     = boost::asio::steady_timer;
    using Executor  = boost::asio::io_context::executor_type;

    // Construct from an already-accepted socket (server side)
    Connection(TcpSocket sock,
               NodeId remote_id,
               crypto::SessionKeys session_keys,
               bool compression_enabled,
               std::shared_ptr<spdlog::logger> logger);

    // Construct for outbound connection (client side)
    static std::shared_ptr<Connection> make_outbound(
        boost::asio::io_context& ioc,
        const Endpoint& remote,
        NodeId remote_id,
        crypto::SessionKeys session_keys,
        bool compression_enabled,
        std::shared_ptr<spdlog::logger> logger);

    ~Connection();

    // Non-copyable
    Connection(const Connection&)            = delete;
    Connection& operator=(const Connection&) = delete;

    // ── Connect / disconnect ──────────────────────────────────
    boost::asio::awaitable<bool> connect(const Endpoint& remote,
                                         std::size_t max_retries = 10);
    void disconnect(std::string_view reason = "normal");

    // ── Send ──────────────────────────────────────────────────
    // Thread-safe: can be called from any thread
    void send(Bytes message);

    // ── Receive loop — drives the connection ──────────────────
    boost::asio::awaitable<void> run();

    // ── Heartbeat ─────────────────────────────────────────────
    void start_heartbeat();
    void stop_heartbeat();

    // ── Callbacks ─────────────────────────────────────────────
    void on_message(MessageHandler h) { msg_handler_ = std::move(h); }
    void on_disconnect(DisconnectHandler h) { disc_handler_ = std::move(h); }
    void on_state_change(StateChangeHandler h) { state_handler_ = std::move(h); }

    // ── Accessors ─────────────────────────────────────────────
    [[nodiscard]] NodeId          remote_id()  const noexcept { return remote_id_; }
    [[nodiscard]] ConnectionState state()      const noexcept { return state_.load(); }
    [[nodiscard]] bool            is_alive()   const noexcept {
        return state_.load() == ConnectionState::Connected;
    }
    [[nodiscard]] Endpoint        remote_endpoint() const;
    [[nodiscard]] uint64_t        bytes_sent()   const noexcept { return bytes_sent_.load(); }
    [[nodiscard]] uint64_t        bytes_recv()   const noexcept { return bytes_recv_.load(); }
    [[nodiscard]] TimePoint       last_activity() const noexcept { return last_activity_; }

private:
    boost::asio::awaitable<void> read_loop();
    boost::asio::awaitable<Bytes> read_frame();
    boost::asio::awaitable<void> write_frame(Bytes payload);
    boost::asio::awaitable<void> heartbeat_loop();
    boost::asio::awaitable<bool> do_connect(const Endpoint& remote);

    Bytes compress(ByteSpan data) const;
    Bytes decompress(ByteSpan data) const;

    void set_state(ConnectionState s);
    void handle_error(const std::string& what);

    // Outbound send queue (accessed from multiple threads via strand)
    struct SendQueue {
        std::queue<Bytes> items;
        bool              writing{false};
    };

    TcpSocket                        socket_;
    Strand                           strand_;
    Timer                            heartbeat_timer_;
    Timer                            timeout_timer_;

    NodeId                           remote_id_;
    Endpoint                         remote_endpoint_cache_;
    crypto::SessionKeys              session_keys_;
    bool                             compression_enabled_;

    std::atomic<ConnectionState>     state_{ConnectionState::Disconnected};
    std::atomic<uint64_t>            bytes_sent_{0};
    std::atomic<uint64_t>            bytes_recv_{0};
    TimePoint                        last_activity_{};

    SendQueue                        send_queue_;

    MessageHandler                   msg_handler_;
    DisconnectHandler                disc_handler_;
    StateChangeHandler               state_handler_;

    std::shared_ptr<spdlog::logger>  logger_;

    // Reconnect state
    std::size_t                      reconnect_attempts_{0};
    Endpoint                         reconnect_target_;
    bool                             is_outbound_{false};
};

} // namespace p2p::transport
