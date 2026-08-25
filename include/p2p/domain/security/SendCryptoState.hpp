#pragma once

// include/p2p/domain/security/SendCryptoState.hpp
// State for the sending side of a SecureSession.

#include "p2p/common/Result.hpp"
#include "p2p/domain/security/EncryptedPayload.hpp"
#include "p2p/domain/security/ICryptoProvider.hpp"
#include "p2p/domain/security/SessionKey.hpp"

#include <cstdint>
#include <mutex>
#include <span>

namespace p2p {

/// Encapsulates send-side encryption state with thread-safe sequence incrementation and key rotation.
class SendCryptoState {
public:
    explicit SendCryptoState(SessionKey key) noexcept;

    // Move-only
    SendCryptoState(SendCryptoState&&) noexcept;
    SendCryptoState& operator=(SendCryptoState&&) noexcept;
    SendCryptoState(const SendCryptoState&) = delete;
    SendCryptoState& operator=(const SendCryptoState&) = delete;

    [[nodiscard]] std::uint64_t nextSequence() noexcept;

    [[nodiscard]] Result<EncryptedPayload> encrypt(
        std::span<const std::byte> plaintext,
        std::span<const std::byte> aad,
        const ICryptoProvider&    crypto);

    void rotateKey(SessionKey newKey) noexcept;

    [[nodiscard]] std::uint64_t currentSequence() const noexcept;

private:
    mutable std::mutex mutex_;
    SessionKey         key_;
    std::uint64_t      sequence_{0};
};

}  // namespace p2p
