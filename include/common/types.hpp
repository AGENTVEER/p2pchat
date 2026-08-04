#pragma once

// ============================================================
// common/types.hpp
// Fundamental types used throughout the entire codebase
// ============================================================

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace p2p {

// ── Time ─────────────────────────────────────────────────────
using Clock     = std::chrono::system_clock;
using TimePoint = Clock::time_point;
using Duration  = Clock::duration;
using Ms        = std::chrono::milliseconds;
using Seconds   = std::chrono::seconds;

inline TimePoint now() noexcept { return Clock::now(); }

inline int64_t now_ms() noexcept {
    return std::chrono::duration_cast<Ms>(Clock::now().time_since_epoch()).count();
}

// ── Byte containers ────────────────────────────────────────────
using Bytes  = std::vector<uint8_t>;
using ByteSpan = std::span<const uint8_t>;

// ── Node ID (160-bit / 20 bytes, Kademlia) ────────────────────
struct NodeId {
    static constexpr std::size_t SIZE = 20;
    std::array<uint8_t, SIZE> data{};

    // XOR distance
    [[nodiscard]] NodeId operator^(const NodeId& rhs) const noexcept {
        NodeId result;
        for (std::size_t i = 0; i < SIZE; ++i)
            result.data[i] = data[i] ^ rhs.data[i];
        return result;
    }

    [[nodiscard]] bool operator==(const NodeId& rhs) const noexcept {
        return data == rhs.data;
    }
    [[nodiscard]] bool operator!=(const NodeId& rhs) const noexcept {
        return data != rhs.data;
    }
    [[nodiscard]] bool operator<(const NodeId& rhs) const noexcept {
        return data < rhs.data;
    }

    // Leading zeros in XOR distance — used for bucket indexing
    [[nodiscard]] int leading_zeros() const noexcept {
        for (std::size_t i = 0; i < SIZE; ++i) {
            if (data[i] != 0) {
                // Count leading zeros in this byte
                uint8_t b = data[i];
                int lz = 0;
                while ((b & 0x80) == 0) { b <<= 1; ++lz; }
                return static_cast<int>(i * 8) + static_cast<int>(lz);;
            }
        }
        return static_cast<int>(SIZE * 8);
    }

    // Bit length of the XOR distance (index of highest set bit + 1)
    [[nodiscard]] int bit_length() const noexcept {
        return static_cast<int>(SIZE * 8) - leading_zeros();
    }

    [[nodiscard]] std::string to_hex() const;
    [[nodiscard]] static NodeId from_hex(std::string_view hex);
    [[nodiscard]] static NodeId random();
    [[nodiscard]] static NodeId from_bytes(ByteSpan b);
    [[nodiscard]] Bytes to_bytes() const;
};

// Hasher for use in unordered containers
struct NodeIdHash {
    std::size_t operator()(const NodeId& id) const noexcept {
        // FNV-1a
        std::size_t h = 14695981039346656037ULL;
        for (auto b : id.data) {
            h ^= static_cast<std::size_t>(b);
            h *= 1099511628211ULL;
        }
        return h;
    }
};

// ── Network endpoint ──────────────────────────────────────────
struct Endpoint {
    std::string host;
    uint16_t    port{0};

    [[nodiscard]] std::string to_string() const {
        return host + ":" + std::to_string(port);
    }

    [[nodiscard]] bool operator==(const Endpoint& rhs) const noexcept {
        return host == rhs.host && port == rhs.port;
    }
};

// ── Node descriptor ───────────────────────────────────────────
struct NodeInfo {
    NodeId   id;
    Endpoint endpoint;
    TimePoint last_seen{};

    [[nodiscard]] bool is_stale(Duration ttl) const noexcept {
        return (now() - last_seen) > ttl;
    }
};

// ── Result type ───────────────────────────────────────────────
template<typename T, typename E = std::string>
struct Result {
    std::optional<T> value;
    std::optional<E> error;

    [[nodiscard]] bool ok() const noexcept { return value.has_value(); }
    [[nodiscard]] const T& get() const { return *value; }
    [[nodiscard]] T& get() { return *value; }
    [[nodiscard]] const E& err() const { return *error; }

    static Result<T, E> Ok(T v) {
        Result r;
        r.value = std::move(v);
        return r;
    }
    static Result<T, E> Err(E e) {
        Result r;
        r.error = std::move(e);
        return r;
    }
};

// ── Delivery status ───────────────────────────────────────────
enum class DeliveryStatus : uint8_t {
    Sent      = 0,
    Delivered = 1,
    Read      = 2,
    Failed    = 3
};

// ── Presence status ───────────────────────────────────────────
enum class PresenceStatus : uint8_t {
    Online  = 0,
    Away    = 1,
    Busy    = 2,
    Offline = 3
};

// ── Constants ─────────────────────────────────────────────────
inline constexpr uint32_t PROTOCOL_VERSION     = 1;
inline constexpr uint32_t PROTOCOL_MIN_VERSION = 1;
inline constexpr int      KADEMLIA_K           = 20;   // bucket size
inline constexpr int      KADEMLIA_ALPHA        = 3;   // parallelism
inline constexpr int      KADEMLIA_BITS         = 160; // ID space
inline constexpr int      MAX_MESSAGE_SIZE      = 64 * 1024 * 1024; // 64MB
inline constexpr int      CHUNK_SIZE            = 64 * 1024;        // 64KB
inline constexpr Duration HEARTBEAT_INTERVAL    = Seconds{30};
inline constexpr Duration PEER_TIMEOUT          = Seconds{120};
inline constexpr Duration BUCKET_REFRESH        = Seconds{3600};
inline constexpr Duration VALUE_TTL             = Seconds{86400};    // 24h
inline constexpr Duration RECONNECT_INITIAL     = Seconds{1};
inline constexpr Duration RECONNECT_MAX         = Seconds{60};

} // namespace p2p
