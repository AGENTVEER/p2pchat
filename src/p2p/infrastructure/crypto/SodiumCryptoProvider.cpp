// src/p2p/infrastructure/crypto/SodiumCryptoProvider.cpp

#include "p2p/infrastructure/crypto/SodiumCryptoProvider.hpp"
#include "p2p/common/Error.hpp"

#include <sodium.h>
#include <algorithm>

namespace p2p {

std::array<std::byte, 24> SodiumCryptoProvider::constructNonce(
    const std::array<std::byte, 4>& prefix,
    std::uint64_t                   sequence) noexcept {
    // 24 bytes total:
    // [0..3]: prefix (4 bytes)
    // [4..15]: zeros (12 bytes)
    // [16..23]: sequence big-endian (8 bytes)
    std::array<std::byte, 24> nonce{};
    std::copy_n(prefix.begin(), 4, nonce.begin());

    for (std::size_t i = 0; i < 8; ++i) {
        nonce[16 + i] = static_cast<std::byte>((sequence >> (56 - i * 8)) & 0xFF);
    }
    return nonce;
}

Result<EncryptedPayload> SodiumCryptoProvider::encrypt(
    const SessionKey&          key,
    std::uint64_t              sequence,
    std::span<const std::byte> plaintext,
    std::span<const std::byte> aad) const {
    EncryptedPayload result;
    result.sequence = sequence;
    result.nonce = constructNonce(key.noncePrefix(), sequence);

    // crypto_aead_xchacha20poly1305_ietf_ABYTES = 16
    result.ciphertext.resize(plaintext.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES);
    unsigned long long cipherLen = 0;

    int rc = crypto_aead_xchacha20poly1305_ietf_encrypt(
        reinterpret_cast<unsigned char*>(result.ciphertext.data()),
        &cipherLen,
        reinterpret_cast<const unsigned char*>(plaintext.data()),
        plaintext.size(),
        reinterpret_cast<const unsigned char*>(aad.data()),
        aad.size(),
        nullptr,
        reinterpret_cast<const unsigned char*>(result.nonce.data()),
        reinterpret_cast<const unsigned char*>(key.keyBytes().data())
    );

    if (rc != 0) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "XChaCha20-Poly1305 encryption failed"));
    }

    result.ciphertext.resize(cipherLen);

    // Extract auth tag (last 16 bytes)
    if (result.ciphertext.size() >= 16) {
        std::copy_n(result.ciphertext.end() - 16, 16, result.authTag.begin());
    }

    return result;
}

Result<std::vector<std::byte>> SodiumCryptoProvider::decrypt(
    const SessionKey&         key,
    const EncryptedPayload&   payload,
    std::span<const std::byte> aad) const {
    if (payload.ciphertext.size() < crypto_aead_xchacha20poly1305_ietf_ABYTES) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "Ciphertext shorter than authentication tag"));
    }

    std::vector<std::byte> plaintext(payload.ciphertext.size() - crypto_aead_xchacha20poly1305_ietf_ABYTES);
    unsigned long long plainLen = 0;

    int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
        reinterpret_cast<unsigned char*>(plaintext.data()),
        &plainLen,
        nullptr,
        reinterpret_cast<const unsigned char*>(payload.ciphertext.data()),
        payload.ciphertext.size(),
        reinterpret_cast<const unsigned char*>(aad.data()),
        aad.size(),
        reinterpret_cast<const unsigned char*>(payload.nonce.data()),
        reinterpret_cast<const unsigned char*>(key.keyBytes().data())
    );

    if (rc != 0) {
        return std::unexpected(Error::make(ErrorCode::AuthenticationFailed, "AEAD authentication tag validation failed (tampered ciphertext)"));
    }

    plaintext.resize(plainLen);
    return plaintext;
}

}  // namespace p2p
