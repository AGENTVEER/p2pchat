#pragma once

// include/p2p/domain/security/IKeyExchange.hpp
// Port interface for X25519 Diffie-Hellman key exchange.

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PublicKey.hpp"

#include <array>
#include <cstddef>

namespace p2p {

/// X25519 ephemeral key exchange port.
///
/// Thread safety: implementations must document their own guarantees.
class IKeyExchange {
public:
    static constexpr std::size_t SHARED_SECRET_SIZE = 32;

    virtual ~IKeyExchange() noexcept = default;

    /// Compute the X25519 shared secret from the peer's public key.
    [[nodiscard]] virtual Result<std::array<std::byte, SHARED_SECRET_SIZE>> computeShared(
        const PublicKey& peerPublicKey) const = 0;

    /// Return our ephemeral X25519 public key.
    [[nodiscard]] virtual PublicKey getPublicKey() const = 0;
};

}  // namespace p2p
