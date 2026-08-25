#pragma once

// include/p2p/domain/identity/KeyPair.hpp
// Owns the Ed25519 private key material.
//
// SECURITY: privateKey bytes must be zeroized on destruction.
// The private key must never be logged or serialized in plaintext.

#include "p2p/domain/identity/NodeIdentity.hpp"

#include <array>
#include <cstddef>
#include <cstring>

namespace p2p {

/// Ed25519 key pair. Owns the 64-byte extended private key (seed + public key).
/// The destructor zeroizes private key memory.
///
/// Thread safety: Not thread-safe. Must be owned by a single component (IdentityService).
class KeyPair {
public:
    static constexpr std::size_t PRIVATE_KEY_SIZE = 64;  // Ed25519 sk = seed (32) + pk (32)
    static constexpr std::size_t SEED_SIZE = 32;

    KeyPair() noexcept = default;

    KeyPair(NodeIdentity identity, std::array<std::byte, PRIVATE_KEY_SIZE> sk) noexcept
        : identity_{std::move(identity)}, privateKey_{sk} {}

    ~KeyPair() noexcept {
        // Zeroize private key material.
        volatile std::byte* p = privateKey_.data();
        for (std::size_t i = 0; i < PRIVATE_KEY_SIZE; ++i) {
            p[i] = std::byte{0};
        }
    }

    // Non-copyable; only movable (private key must have one owner).
    KeyPair(const KeyPair&) = delete;
    KeyPair& operator=(const KeyPair&) = delete;

    KeyPair(KeyPair&& other) noexcept
        : identity_{std::move(other.identity_)}, privateKey_{other.privateKey_} {
        volatile std::byte* p = other.privateKey_.data();
        for (std::size_t i = 0; i < PRIVATE_KEY_SIZE; ++i) p[i] = std::byte{0};
    }

    KeyPair& operator=(KeyPair&& other) noexcept {
        if (this != &other) {
            identity_ = std::move(other.identity_);
            privateKey_ = other.privateKey_;
            volatile std::byte* p = other.privateKey_.data();
            for (std::size_t i = 0; i < PRIVATE_KEY_SIZE; ++i) p[i] = std::byte{0};
        }
        return *this;
    }

    [[nodiscard]] const NodeIdentity& identity() const noexcept { return identity_; }

    /// Grants read-only access to the raw private key bytes.
    /// SECURITY: never log or persist these bytes unencrypted.
    [[nodiscard]] const std::array<std::byte, PRIVATE_KEY_SIZE>& privateKeyBytes() const noexcept {
        return privateKey_;
    }

private:
    NodeIdentity                             identity_;
    std::array<std::byte, PRIVATE_KEY_SIZE>  privateKey_{};
};

}  // namespace p2p
