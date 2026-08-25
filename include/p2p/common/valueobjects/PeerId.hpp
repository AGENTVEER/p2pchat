#pragma once

// include/p2p/common/valueobjects/PeerId.hpp
// Strong type for a 20-byte peer identifier (SHA-1 of public key).

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace p2p {

/// 20-byte peer identifier. Immutable value object.
///
/// The value is derived from the node's Ed25519 public key:
///   PeerId = SHA-1(publicKey)
///
/// Thread safety: immutable after construction — safe to share across threads.
struct PeerId {
    static constexpr std::size_t SIZE = 20;

    std::array<std::byte, SIZE> value{};

    PeerId() noexcept = default;

    explicit PeerId(std::array<std::byte, SIZE> bytes) noexcept
        : value{bytes} {}

    /// Construct from raw pointer + length. Throws if size != SIZE.
    static PeerId fromBytes(std::span<const std::byte> bytes) {
        if (bytes.size() != SIZE) {
            throw std::invalid_argument{"PeerId requires exactly 20 bytes"};
        }
        PeerId id;
        std::copy(bytes.begin(), bytes.end(), id.value.begin());
        return id;
    }

    /// Parse from hex string (40 hex characters).
    [[nodiscard]] static PeerId fromHex(std::string_view hex);

    /// Encode as 40-character lowercase hex string.
    [[nodiscard]] std::string toHex() const;

    /// XOR distance (Kademlia). Returns raw 20-byte array.
    [[nodiscard]] std::array<std::byte, SIZE> xorDistance(const PeerId& other) const noexcept {
        std::array<std::byte, SIZE> dist{};
        for (std::size_t i = 0; i < SIZE; ++i) {
            dist[i] = value[i] ^ other.value[i];
        }
        return dist;
    }

    /// Leading zero bits (Kademlia bucket index = 159 - leadingZeroBits).
    [[nodiscard]] int leadingZeroBits() const noexcept;

    [[nodiscard]] bool isZero() const noexcept {
        for (auto b : value) {
            if (b != std::byte{0}) return false;
        }
        return true;
    }

    auto operator<=>(const PeerId&) const noexcept = default;
    bool operator==(const PeerId&) const noexcept = default;
};

}  // namespace p2p

// ── std::hash specialization ─────────────────────────────────────────────────
template <>
struct std::hash<p2p::PeerId> {
    std::size_t operator()(const p2p::PeerId& id) const noexcept {
        std::size_t seed = 0;
        for (auto b : id.value) {
            seed ^= static_cast<std::size_t>(b)
                    + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        }
        return seed;
    }
};
