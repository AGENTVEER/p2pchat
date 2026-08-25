#pragma once

// include/p2p/domain/security/EncryptedPayload.hpp

#include <array>
#include <cstddef>
#include <vector>

namespace p2p {

/// The result of AEAD encryption: ciphertext + nonce + auth tag.
struct EncryptedPayload {
    std::vector<std::byte>         ciphertext;
    std::array<std::byte, 24>      nonce;     ///< XChaCha20-Poly1305 uses 24-byte nonce
    std::array<std::byte, 16>      authTag;   ///< Included in ciphertext for AEAD, kept separately for framing

    /// Sequence number that was used to generate the nonce prefix.
    std::uint64_t sequence{0};

    EncryptedPayload() noexcept = default;
};

}  // namespace p2p
