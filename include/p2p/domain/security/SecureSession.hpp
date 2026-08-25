#pragma once

// include/p2p/domain/security/SecureSession.hpp
// Secure end-to-end cryptographic session between two peers.

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/SessionId.hpp"
#include "p2p/domain/security/EncryptedPayload.hpp"
#include "p2p/domain/security/ICryptoProvider.hpp"
#include "p2p/domain/security/IKeyDerivation.hpp"
#include "p2p/domain/security/ReceiveCryptoState.hpp"
#include "p2p/domain/security/SendCryptoState.hpp"

#include <memory>
#include <span>
#include <vector>

namespace p2p {

/// An established, authenticated, encrypted bidirectional session with separate send/receive states.
class SecureSession {
public:
    SecureSession(
        SessionId                         sessionId,
        PeerId                            peerId,
        SendCryptoState                   sendState,
        ReceiveCryptoState                recvState,
        std::shared_ptr<ICryptoProvider>  crypto,
        std::shared_ptr<IKeyDerivation>   kdf = nullptr) noexcept;

    // Move-only
    SecureSession(SecureSession&&) noexcept = default;
    SecureSession& operator=(SecureSession&&) noexcept = default;
    SecureSession(const SecureSession&) = delete;
    SecureSession& operator=(const SecureSession&) = delete;

    [[nodiscard]] const SessionId& sessionId() const noexcept { return sessionId_; }
    [[nodiscard]] const PeerId&    peerId() const noexcept { return peerId_; }

    /// Encrypt plaintext for wire transmission.
    [[nodiscard]] Result<EncryptedPayload> encrypt(
        std::span<const std::byte> plaintext,
        std::span<const std::byte> aad = {}) noexcept;

    /// Decrypt wire payload.
    [[nodiscard]] Result<std::vector<std::byte>> decrypt(
        const EncryptedPayload&    envelope,
        std::span<const std::byte> aad = {}) noexcept;

    /// Generate new key params for rekeying.
    [[nodiscard]] Result<std::vector<std::byte>> generateNextKeyParams();

    /// Apply rekey params to both send and receive states.
    [[nodiscard]] Result<void> applyRekey(std::span<const std::byte> params);

    /// Check if sequence limit is approaching (trigger rekey if near 2^32).
    [[nodiscard]] bool needsRekey() const noexcept;

private:
    SessionId                        sessionId_;
    PeerId                           peerId_;
    SendCryptoState                  sendState_;
    ReceiveCryptoState               recvState_;
    std::shared_ptr<ICryptoProvider> crypto_;
    std::shared_ptr<IKeyDerivation>  kdf_;
};

}  // namespace p2p
