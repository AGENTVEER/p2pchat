#pragma once

// ============================================================
// nat/stun_client.hpp
// STUN client (RFC 5389)
//
// Discovers the external IP:port of this node by sending a
// Binding Request to a STUN server and parsing the response.
//
// Supports:
//   - Basic STUN Binding Request / Response
//   - XOR-MAPPED-ADDRESS attribute
//   - MAPPED-ADDRESS attribute (fallback)
//   - Message integrity (HMAC-SHA1 for TURN)
//   - Fingerprint verification
// ============================================================

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/types.hpp"

namespace p2p::nat {

// ── STUN message types ────────────────────────────────────────
inline constexpr uint16_t STUN_BINDING_REQUEST    = 0x0001;
inline constexpr uint16_t STUN_BINDING_RESPONSE   = 0x0101;
inline constexpr uint16_t STUN_BINDING_ERROR       = 0x0111;

// ── STUN attribute types ──────────────────────────────────────
inline constexpr uint16_t STUN_ATTR_MAPPED_ADDRESS     = 0x0001;
inline constexpr uint16_t STUN_ATTR_XOR_MAPPED_ADDRESS = 0x0020;
inline constexpr uint16_t STUN_ATTR_ERROR_CODE         = 0x0009;
inline constexpr uint16_t STUN_ATTR_MESSAGE_INTEGRITY  = 0x0008;
inline constexpr uint16_t STUN_ATTR_FINGERPRINT        = 0x8028;
inline constexpr uint16_t STUN_ATTR_SOFTWARE           = 0x8022;

// ── Magic cookie ──────────────────────────────────────────────
inline constexpr uint32_t STUN_MAGIC_COOKIE = 0x2112A442;

// ── STUN 20-byte header ───────────────────────────────────────
struct StunHeader {
    uint16_t type{0};
    uint16_t length{0};     // payload length (excl. 20-byte header)
    uint32_t magic{STUN_MAGIC_COOKIE};
    uint8_t  transaction_id[12]{};  // 96-bit random
};

// ── Discovered external address ───────────────────────────────
struct MappedAddress {
    std::string ip;
    uint16_t    port{0};
};

class StunClient {
public:
    StunClient(boost::asio::io_context& ioc,
               std::string server_host,
               uint16_t    server_port,
               std::shared_ptr<spdlog::logger> logger);
    ~StunClient();

    // Perform a STUN Binding Request.
    // Returns the external address if successful.
    boost::asio::awaitable<std::optional<MappedAddress>> discover();

    // Perform repeated discovery to detect symmetric NAT behaviour.
    boost::asio::awaitable<bool> detect_symmetric_nat(
        const std::string& server2_host, uint16_t server2_port);

private:
    boost::asio::awaitable<std::optional<MappedAddress>>
    send_binding_request(boost::asio::ip::udp::socket& sock,
                         const boost::asio::ip::udp::endpoint& server_ep);

    // Parse STUN response; returns XOR-MAPPED-ADDRESS if present
    std::optional<MappedAddress> parse_response(
        const uint8_t* buf, std::size_t len,
        const uint8_t* transaction_id) const;

    // Build a Binding Request into buf; returns total length
    std::size_t build_binding_request(uint8_t* buf,
                                      std::size_t buf_size,
                                      uint8_t* out_transaction_id) const;

    boost::asio::io_context&        ioc_;
    std::string                     server_host_;
    uint16_t                        server_port_;
    std::shared_ptr<spdlog::logger> logger_;
};

} // namespace p2p::nat
