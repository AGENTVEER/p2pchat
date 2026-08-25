#pragma once

// include/p2p/domain/security/ICryptoProvider.hpp
// Port interface for AEAD encryption/decryption.
// Infrastructure: SodiumCryptoProvider (XChaCha20-Poly1305)
//
// ADR-005: AES-GCM is replaced by XChaCha20-Poly1305 (libsodium
// crypto_secretbox_xchacha20poly1305_easy) for superior nonce safety and
// no hardware acceleration requirement. The interface is unchanged.

#include "p2p/common/Result.hpp"
#include "p2p/domain/security/EncryptedPayload.hpp"
#include "p2p/domain/security/SessionKey.hpp"

#include <span>
#include <vector>

namespace p2p {

/// AEAD encryption/decryption port.
///
/// All nonces must be unique per (key, nonce) pair. The implementation
/// derives nonces from (noncePrefix || sequence), ensuring uniqueness
/// as long as sequence numbers are never reused within a session.
class ICryptoProvider {
public:
    virtual ~ICryptoProvider() noexcept = default;

    /// Encrypt plaintext with AEAD.
    /// @param key      Session key (32 bytes)
    /// @param sequence Sequence counter → used to construct nonce
    /// @param plaintext  Data to encrypt
    /// @param aad      Additional authenticated data (not encrypted)
    [[nodiscard]] virtual Result<EncryptedPayload> encrypt(
        const SessionKey&          key,
        std::uint64_t              sequence,
        std::span<const std::byte> plaintext,
        std::span<const std::byte> aad) const = 0;

    /// Decrypt and authenticate AEAD ciphertext.
    /// Returns Error if authentication fails (tag mismatch).
    [[nodiscard]] virtual Result<std::vector<std::byte>> decrypt(
        const SessionKey&         key,
        const EncryptedPayload&   payload,
        std::span<const std::byte> aad) const = 0;
};

}  // namespace p2p
