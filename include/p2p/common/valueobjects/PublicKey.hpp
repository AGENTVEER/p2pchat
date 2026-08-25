#pragma once

// include/p2p/common/valueobjects/PublicKey.hpp
// 32-byte Ed25519 public key. Immutable value object.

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

struct PublicKey {
    static constexpr std::size_t SIZE = 32;

    std::array<std::byte, SIZE> value{};

    PublicKey() noexcept = default;
    explicit PublicKey(std::array<std::byte, SIZE> bytes) noexcept : value{bytes} {}

    static PublicKey fromBytes(std::span<const std::byte> bytes) {
        if (bytes.size() != SIZE) {
            throw std::invalid_argument{"PublicKey requires exactly 32 bytes"};
        }
        PublicKey k;
        std::copy(bytes.begin(), bytes.end(), k.value.begin());
        return k;
    }

    [[nodiscard]] static PublicKey fromHex(std::string_view hex);
    [[nodiscard]] std::string toHex() const;

    [[nodiscard]] bool isZero() const noexcept {
        for (auto b : value) {
            if (b != std::byte{0}) return false;
        }
        return true;
    }

    auto operator<=>(const PublicKey&) const noexcept = default;
    bool operator==(const PublicKey&) const noexcept = default;
};

}  // namespace p2p

template <>
struct std::hash<p2p::PublicKey> {
    std::size_t operator()(const p2p::PublicKey& k) const noexcept {
        std::size_t seed = 0;
        for (auto b : k.value) {
            seed ^= static_cast<std::size_t>(b)
                    + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        }
        return seed;
    }
};
