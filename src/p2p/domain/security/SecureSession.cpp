// src/p2p/domain/security/SecureSession.cpp

#include "p2p/domain/security/SecureSession.hpp"
#include "p2p/common/Error.hpp"

#include <random>

namespace p2p {

SecureSession::SecureSession(
    SessionId                        sessionId,
    PeerId                           peerId,
    SendCryptoState                  sendState,
    ReceiveCryptoState               recvState,
    std::shared_ptr<ICryptoProvider> crypto,
    std::shared_ptr<IKeyDerivation>  kdf) noexcept
    : sessionId_{std::move(sessionId)},
      peerId_{std::move(peerId)},
      sendState_{std::move(sendState)},
      recvState_{std::move(recvState)},
      crypto_{std::move(crypto)},
      kdf_{std::move(kdf)} {}

Result<EncryptedPayload> SecureSession::encrypt(
    std::span<const std::byte> plaintext,
    std::span<const std::byte> aad) noexcept {
    if (!crypto_) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "No crypto provider configured"));
    }
    return sendState_.encrypt(plaintext, aad, *crypto_);
}

Result<std::vector<std::byte>> SecureSession::decrypt(
    const EncryptedPayload&    envelope,
    std::span<const std::byte> aad) noexcept {
    if (!crypto_) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "No crypto provider configured"));
    }
    return recvState_.decrypt(envelope, aad, *crypto_);
}

bool SecureSession::needsRekey() const noexcept {
    constexpr std::uint64_t REKEY_THRESHOLD = 0x80000000ULL; // 2^31 packets
    return sendState_.currentSequence() >= REKEY_THRESHOLD;
}

Result<std::vector<std::byte>> SecureSession::generateNextKeyParams() {
    // Generate 32 bytes of random secret material for rekeying
    std::vector<std::byte> secret(32);
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    for (std::size_t i = 0; i < 32; ++i) {
        secret[i] = static_cast<std::byte>(rng() & 0xFF);
    }
    return secret;
}

Result<void> SecureSession::applyRekey(std::span<const std::byte> params) {
    if (!kdf_) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "No KDF provider configured for rekey"));
    }
    auto newSendKey = kdf_->derive(params, "p2p_rekey_send");
    if (!newSendKey.has_value()) {
        return std::unexpected(newSendKey.error());
    }
    auto newRecvKey = kdf_->derive(params, "p2p_rekey_recv");
    if (!newRecvKey.has_value()) {
        return std::unexpected(newRecvKey.error());
    }

    sendState_.rotateKey(std::move(*newSendKey));
    recvState_.rotateKey(std::move(*newRecvKey));
    return {};
}

}  // namespace p2p
