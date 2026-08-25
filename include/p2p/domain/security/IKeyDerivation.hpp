#pragma once

// include/p2p/domain/security/IKeyDerivation.hpp
// Port interface for HKDF key derivation.

#include "p2p/common/Result.hpp"
#include "p2p/domain/security/SessionKey.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace p2p {

/// Key derivation port using HKDF (HMAC-based Extract-and-Expand Key Derivation).
class IKeyDerivation {
public:
    virtual ~IKeyDerivation() noexcept = default;

    /// Derive a SessionKey (32 bytes key + 4 bytes nonce prefix) from a shared secret and context string.
    [[nodiscard]] virtual Result<SessionKey> derive(
        std::span<const std::byte> sharedSecret,
        std::string_view           info) const = 0;
};

}  // namespace p2p
