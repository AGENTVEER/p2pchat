#pragma once

// include/p2p/domain/identity/ISigner.hpp
// Port interface for Ed25519 signing and verification.
// Infrastructure: SodiumSigner (libsodium)

#include <cstddef>
#include <span>
#include <vector>

#include "p2p/common/valueobjects/PublicKey.hpp"

namespace p2p {

/// Ed25519 signing and signature verification interface.
///
/// Implementations MUST NOT log the private key under any circumstances.
///
/// Thread safety: implementations should document their own guarantees.
class ISigner {
public:
    static constexpr std::size_t SIGNATURE_SIZE = 64;

    virtual ~ISigner() noexcept = default;

    /// Sign data. Returns the 64-byte Ed25519 signature.
    /// The signing key is owned by the implementation.
    [[nodiscard]] virtual std::vector<std::byte> sign(
        std::span<const std::byte> data) const = 0;

    /// Verify an Ed25519 signature against a public key.
    /// Returns true if the signature is valid.
    [[nodiscard]] virtual bool verify(
        std::span<const std::byte> data,
        std::span<const std::byte> signature,
        const PublicKey&           pubKey) const = 0;
};

}  // namespace p2p
