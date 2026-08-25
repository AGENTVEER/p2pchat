#pragma once

// include/p2p/domain/security/ReceiveCryptoState.hpp
// State for the receiving side of a SecureSession.

#include "p2p/common/Result.hpp"
#include "p2p/domain/security/EncryptedPayload.hpp"
#include "p2p/domain/security/ICryptoProvider.hpp"
#include "p2p/domain/security/ReplayWindow.hpp"
#include "p2p/domain/security/SessionKey.hpp"

#include <mutex>
#include <span>
#include <vector>

namespace p2p {

/// Encapsulates receive-side decryption state with sliding replay window and key rotation.
class ReceiveCryptoState {
public:
    explicit ReceiveCryptoState(SessionKey key) noexcept;

    // Move-only
    ReceiveCryptoState(ReceiveCryptoState&&) noexcept;
    ReceiveCryptoState& operator=(ReceiveCryptoState&&) noexcept;
    ReceiveCryptoState(const ReceiveCryptoState&) = delete;
    ReceiveCryptoState& operator=(const ReceiveCryptoState&) = delete;

    [[nodiscard]] Result<std::vector<std::byte>> decrypt(
        const EncryptedPayload& payload,
        std::span<const std::byte> aad,
        const ICryptoProvider&    crypto);

    void rotateKey(SessionKey newKey) noexcept;

private:
    mutable std::mutex mutex_;
    SessionKey         key_;
    ReplayWindow       replayWindow_;
};

}  // namespace p2p
