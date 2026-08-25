#pragma once

// src/p2p/infrastructure/crypto/SodiumCryptoProvider.hpp
// AEAD implementation using XChaCha20-Poly1305 (libsodium crypto_aead_xchacha20poly1305_ietf).

#include "p2p/domain/security/ICryptoProvider.hpp"

namespace p2p {

class SodiumCryptoProvider : public ICryptoProvider {
public:
    [[nodiscard]] Result<EncryptedPayload> encrypt(
        const SessionKey&          key,
        std::uint64_t              sequence,
        std::span<const std::byte> plaintext,
        std::span<const std::byte> aad) const override;

    [[nodiscard]] Result<std::vector<std::byte>> decrypt(
        const SessionKey&         key,
        const EncryptedPayload&   payload,
        std::span<const std::byte> aad) const override;

    [[nodiscard]] static std::array<std::byte, 24> constructNonce(
        const std::array<std::byte, 4>& prefix,
        std::uint64_t                   sequence) noexcept;
};

}  // namespace p2p
