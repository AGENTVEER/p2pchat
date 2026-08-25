#pragma once

// src/p2p/infrastructure/crypto/SodiumKeyExchange.hpp

#include "p2p/domain/security/IKeyExchange.hpp"

#include <array>

namespace p2p {

/// Ephemeral X25519 key exchange implementation.
class SodiumKeyExchange : public IKeyExchange {
public:
    SodiumKeyExchange();
    ~SodiumKeyExchange() noexcept;

    // Non-copyable, movable
    SodiumKeyExchange(const SodiumKeyExchange&) = delete;
    SodiumKeyExchange& operator=(const SodiumKeyExchange&) = delete;
    SodiumKeyExchange(SodiumKeyExchange&&) noexcept;
    SodiumKeyExchange& operator=(SodiumKeyExchange&&) noexcept;

    [[nodiscard]] Result<std::array<std::byte, SHARED_SECRET_SIZE>> computeShared(
        const PublicKey& peerPublicKey) const override;

    [[nodiscard]] PublicKey getPublicKey() const override { return publicKey_; }

private:
    PublicKey                 publicKey_;
    std::array<std::byte, 32> privateKey_{};
};

}  // namespace p2p
