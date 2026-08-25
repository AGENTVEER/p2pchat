// src/p2p/common/ValueObjects.cpp
// Implementations for all value object methods (hex encoding, generation, etc.)

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/common/valueobjects/SessionId.hpp"
#include "p2p/common/valueobjects/PublicKey.hpp"
#include "p2p/common/valueobjects/Uuid.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

// ── Hex encoding helpers ──────────────────────────────────────────────────────

constexpr char hexDigits[] = "0123456789abcdef";

std::string bytesToHex(std::span<const std::byte> bytes) {
    std::string result;
    result.reserve(bytes.size() * 2);
    for (auto b : bytes) {
        auto byte = static_cast<unsigned char>(b);
        result.push_back(hexDigits[byte >> 4]);
        result.push_back(hexDigits[byte & 0x0F]);
    }
    return result;
}

std::uint8_t hexDigitValue(char c) {
    if (c >= '0' && c <= '9') return static_cast<std::uint8_t>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<std::uint8_t>(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return static_cast<std::uint8_t>(c - 'A' + 10);
    throw std::invalid_argument{std::string{"Invalid hex character: "} + c};
}

template <std::size_t N>
std::array<std::byte, N> hexToBytes(std::string_view hex) {
    if (hex.size() != N * 2) {
        throw std::invalid_argument{
            "Expected " + std::to_string(N * 2) + " hex chars, got " +
            std::to_string(hex.size())
        };
    }
    std::array<std::byte, N> result{};
    for (std::size_t i = 0; i < N; ++i) {
        result[i] = static_cast<std::byte>(
            (hexDigitValue(hex[i * 2]) << 4) | hexDigitValue(hex[i * 2 + 1])
        );
    }
    return result;
}

// ── UUID v4 generation ────────────────────────────────────────────────────────
std::array<std::byte, 16> generateUuid4() {
    // Use std::random_device for OS entropy; not suitable for cryptographic
    // keys but fine for non-secret identifiers.
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<std::uint64_t> dist;

    std::array<std::byte, 16> bytes{};
    std::uint64_t hi = dist(rng);
    std::uint64_t lo = dist(rng);

    // Set version bits (4) at byte 6
    hi = (hi & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
    // Set variant bits (10) at byte 8
    lo = (lo & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;

    for (std::size_t i = 0; i < 8; ++i) {
        bytes[i]     = static_cast<std::byte>((hi >> (56 - i * 8)) & 0xFF);
        bytes[i + 8] = static_cast<std::byte>((lo >> (56 - i * 8)) & 0xFF);
    }
    return bytes;
}

}  // namespace

// ── PeerId ────────────────────────────────────────────────────────────────────
namespace p2p {

PeerId PeerId::fromHex(std::string_view hex) {
    return PeerId{hexToBytes<SIZE>(hex)};
}

std::string PeerId::toHex() const {
    return bytesToHex(value);
}

int PeerId::leadingZeroBits() const noexcept {
    for (std::size_t i = 0; i < SIZE; ++i) {
        auto byte = static_cast<unsigned char>(value[i]);
        if (byte == 0) continue;
        // Count leading zeros in this byte
        int lz = 0;
        for (int bit = 7; bit >= 0; --bit) {
            if ((byte >> bit) & 1) break;
            ++lz;
        }
        return static_cast<int>(i * 8) + lz;
    }
    return static_cast<int>(SIZE * 8);
}

// ── PublicKey ─────────────────────────────────────────────────────────────────

PublicKey PublicKey::fromHex(std::string_view hex) {
    return PublicKey{hexToBytes<SIZE>(hex)};
}

std::string PublicKey::toHex() const {
    return bytesToHex(value);
}

}  // namespace p2p

// ── UUID16 template specialisations ──────────────────────────────────────────

namespace p2p::detail {

template <typename Derived>
Derived Uuid16<Derived>::fromHex(std::string_view hex) {
    return Derived{hexToBytes<SIZE>(hex)};
}

template <typename Derived>
std::string Uuid16<Derived>::toHex() const {
    return bytesToHex(static_cast<const Derived*>(this)->value);
}

template <typename Derived>
Derived Uuid16<Derived>::generate() {
    return Derived{generateUuid4()};
}

// Explicit instantiations
template struct Uuid16<p2p::MessageId>;
template struct Uuid16<p2p::GroupId>;
template struct Uuid16<p2p::ConversationId>;
template struct Uuid16<p2p::TransferId>;
template struct Uuid16<p2p::SessionId>;

}  // namespace p2p::detail

// ── Per-type generate() forwarders ────────────────────────────────────────────

namespace p2p {

MessageId      MessageId::generate()      { return detail::Uuid16<MessageId>::generate(); }
GroupId        GroupId::generate()        { return detail::Uuid16<GroupId>::generate(); }
ConversationId ConversationId::generate() { return detail::Uuid16<ConversationId>::generate(); }
TransferId     TransferId::generate()     { return detail::Uuid16<TransferId>::generate(); }
SessionId      SessionId::generate()      { return detail::Uuid16<SessionId>::generate(); }

}  // namespace p2p
