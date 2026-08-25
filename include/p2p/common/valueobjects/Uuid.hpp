#pragma once

// include/p2p/common/valueobjects/Uuid.hpp
// Internal 16-byte UUID value object base used by MessageId, GroupId,
// ConversationId, TransferId, and SessionId.

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

namespace p2p::detail {

/// 16-byte UUID-style identifier base.
template <typename Derived>
struct Uuid16 {
    static constexpr std::size_t SIZE = 16;

    std::array<std::byte, SIZE> value{};

    Uuid16() noexcept = default;
    explicit Uuid16(std::array<std::byte, SIZE> bytes) noexcept : value{bytes} {}

    static Derived fromBytes(std::span<const std::byte> bytes) {
        if (bytes.size() != SIZE) {
            throw std::invalid_argument{"UUID requires exactly 16 bytes"};
        }
        Derived id;
        std::copy(bytes.begin(), bytes.end(), id.value.begin());
        return id;
    }

    [[nodiscard]] static Derived fromHex(std::string_view hex);
    [[nodiscard]] std::string toHex() const;

    /// Generate a random v4-style UUID using OS entropy.
    [[nodiscard]] static Derived generate();

    [[nodiscard]] bool isZero() const noexcept {
        for (auto b : value) {
            if (b != std::byte{0}) return false;
        }
        return true;
    }

    auto operator<=>(const Uuid16&) const noexcept = default;
    bool operator==(const Uuid16&) const noexcept = default;
};

}  // namespace p2p::detail
