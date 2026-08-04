// ============================================================
// nat/stun_client.cpp
// STUN client: RFC 5389 Binding Request / Response
// ============================================================

#include "nat/stun_client.hpp"

#include <cstring>
#include <random>
#include <stdexcept>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <spdlog/spdlog.h>

namespace p2p::nat {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;
using udp      = asio::ip::udp;

StunClient::StunClient(asio::io_context& ioc,
                       std::string server_host,
                       uint16_t    server_port,
                       std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , server_host_(std::move(server_host))
    , server_port_(server_port)
    , logger_(std::move(logger))
{}

StunClient::~StunClient() = default;

// ── Build a Binding Request ───────────────────────────────────

std::size_t StunClient::build_binding_request(uint8_t* buf,
                                               std::size_t buf_size,
                                               uint8_t* out_tid) const
{
    // STUN header: 20 bytes
    // [2: type][2: length][4: magic][12: transaction_id]
    static constexpr std::size_t HEADER_SIZE = 20;
    if (buf_size < HEADER_SIZE) return 0;

    // Type: Binding Request (0x0001)
    buf[0] = 0x00;
    buf[1] = 0x01;
    // Length: 0 (no attributes)
    buf[2] = 0x00;
    buf[3] = 0x00;
    // Magic cookie
    buf[4] = 0x21; buf[5] = 0x12; buf[6] = 0xA4; buf[7] = 0x42;

    // Random 12-byte transaction ID
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<uint8_t> dist(0, 255);
    for (int i = 0; i < 12; ++i) {
        uint8_t b = dist(gen);
        buf[8 + i] = b;
        if (out_tid) out_tid[i] = b;
    }

    return HEADER_SIZE;
}

// ── Parse STUN response ───────────────────────────────────────

std::optional<MappedAddress> StunClient::parse_response(
    const uint8_t* buf, std::size_t len,
    const uint8_t* transaction_id) const
{
    if (len < 20) return std::nullopt;

    // Verify type = Binding Response (0x0101)
    uint16_t type = (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
    if (type != STUN_BINDING_RESPONSE) return std::nullopt;

    // Verify magic cookie
    uint32_t cookie = (static_cast<uint32_t>(buf[4]) << 24)
                    | (static_cast<uint32_t>(buf[5]) << 16)
                    | (static_cast<uint32_t>(buf[6]) << 8)
                    |  static_cast<uint32_t>(buf[7]);
    if (cookie != STUN_MAGIC_COOKIE) return std::nullopt;

    // Verify transaction ID
    if (transaction_id && std::memcmp(buf + 8, transaction_id, 12) != 0) {
        return std::nullopt;
    }

    uint16_t attr_len_total = (static_cast<uint16_t>(buf[2]) << 8) | buf[3];
    std::size_t offset = 20;

    std::optional<MappedAddress> result;

    while (offset + 4 <= 20 + attr_len_total && offset + 4 <= len) {
        uint16_t attr_type = (static_cast<uint16_t>(buf[offset]) << 8)
                           | buf[offset + 1];
        uint16_t attr_len  = (static_cast<uint16_t>(buf[offset + 2]) << 8)
                           | buf[offset + 3];
        offset += 4;

        if (attr_type == STUN_ATTR_XOR_MAPPED_ADDRESS && attr_len >= 8) {
            // [1: reserved][1: family][2: XOR port][4 or 16: XOR addr]
            uint8_t  family  = buf[offset + 1];
            uint16_t xport   = (static_cast<uint16_t>(buf[offset + 2]) << 8)
                              | buf[offset + 3];
            uint16_t port = xport ^ static_cast<uint16_t>(STUN_MAGIC_COOKIE >> 16);

            MappedAddress ma;
            ma.port = port;

            if (family == 0x01) {  // IPv4
                uint32_t xaddr = (static_cast<uint32_t>(buf[offset + 4]) << 24)
                               | (static_cast<uint32_t>(buf[offset + 5]) << 16)
                               | (static_cast<uint32_t>(buf[offset + 6]) << 8)
                               |  static_cast<uint32_t>(buf[offset + 7]);
                uint32_t addr = xaddr ^ STUN_MAGIC_COOKIE;

                ma.ip = std::to_string((addr >> 24) & 0xFF) + "."
                      + std::to_string((addr >> 16) & 0xFF) + "."
                      + std::to_string((addr >> 8)  & 0xFF) + "."
                      + std::to_string( addr        & 0xFF);
                result = ma;
                break;  // prefer XOR-MAPPED-ADDRESS
            }
        } else if (attr_type == STUN_ATTR_MAPPED_ADDRESS && attr_len >= 8
                   && !result) {
            uint8_t  family = buf[offset + 1];
            uint16_t port   = (static_cast<uint16_t>(buf[offset + 2]) << 8)
                            | buf[offset + 3];
            if (family == 0x01) {
                MappedAddress ma;
                ma.port = port;
                ma.ip = std::to_string(buf[offset + 4]) + "."
                      + std::to_string(buf[offset + 5]) + "."
                      + std::to_string(buf[offset + 6]) + "."
                      + std::to_string(buf[offset + 7]);
                result = ma;
            }
        }

        // Advance to next attribute (padded to 4-byte boundary)
        offset += (attr_len + 3) & ~3u;
    }

    return result;
}

// ── Send binding request ──────────────────────────────────────

awaitable<std::optional<MappedAddress>> StunClient::send_binding_request(
    udp::socket& sock,
    const udp::endpoint& server_ep)
{
    uint8_t buf[512]{};
    uint8_t tid[12]{};

    std::size_t req_len = build_binding_request(buf, sizeof(buf), tid);

    // Retry up to 3 times (RFC 5389 recommends exponential backoff)
    for (int attempt = 0; attempt < 3; ++attempt) {
        co_await sock.async_send_to(
            asio::buffer(buf, req_len), server_ep, use_awaitable);

        // Wait for response with 2-second timeout
        uint8_t resp_buf[1024]{};
        udp::endpoint recv_ep;
        asio::steady_timer timer(ioc_);
        timer.expires_after(std::chrono::seconds{2});

        bool got_resp = false;
        std::size_t recv_len = 0;

        // Asio doesn't directly support racing async_receive_from + timer
        // We use co_await with a small polling loop
        for (int poll = 0; poll < 20 && !got_resp; ++poll) {
            // Non-blocking peek
            boost::system::error_code ec;
            recv_len = sock.receive_from(
                asio::buffer(resp_buf), recv_ep,
                udp::socket::message_flags{0}, ec);

            if (!ec && recv_len >= 20) {
                got_resp = true;
                break;
            }

            asio::steady_timer delay(ioc_);
            delay.expires_after(std::chrono::milliseconds{100});
            co_await delay.async_wait(use_awaitable);
        }

        if (got_resp) {
            auto result = parse_response(resp_buf, recv_len, tid);
            if (result) co_return result;
        }
    }

    co_return std::nullopt;
}

// ── discover ─────────────────────────────────────────────────

awaitable<std::optional<MappedAddress>> StunClient::discover() {
    try {
        udp::resolver resolver(ioc_);
        auto results = co_await resolver.async_resolve(
            server_host_, std::to_string(server_port_), use_awaitable);

        if (results.begin() == results.end()) {
            logger_->error("STUN: could not resolve {}", server_host_);
            co_return std::nullopt;
        }

        udp::endpoint server_ep = *results.begin();

        udp::socket sock(ioc_);
        sock.open(udp::v4());
        sock.non_blocking(true);

        auto result = co_await send_binding_request(sock, server_ep);

        if (result) {
            logger_->info("STUN: external address = {}:{}", result->ip, result->port);
        } else {
            logger_->warn("STUN: no response from {}", server_host_);
        }

        co_return result;

    } catch (const std::exception& e) {
        logger_->error("STUN discover failed: {}", e.what());
        co_return std::nullopt;
    }
}

awaitable<bool> StunClient::detect_symmetric_nat(
    const std::string& server2_host, uint16_t server2_port)
{
    // Discover from first STUN server
    auto addr1 = co_await discover();
    if (!addr1) co_return false;

    // Create a second client for the second server
    StunClient c2(ioc_, server2_host, server2_port, logger_);
    auto addr2 = co_await c2.discover();
    if (!addr2) co_return false;

    // If ports differ, we have symmetric NAT
    bool is_symmetric = (addr1->port != addr2->port);
    logger_->info("NAT type detection: server1_port={} server2_port={} symmetric={}",
                  addr1->port, addr2->port, is_symmetric);
    co_return is_symmetric;
}

} // namespace p2p::nat
