// src/p2p/domain/security/ReceiveCryptoState.cpp

#include "p2p/domain/security/ReceiveCryptoState.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

ReceiveCryptoState::ReceiveCryptoState(SessionKey key) noexcept
    : key_{std::move(key)} {}

ReceiveCryptoState::ReceiveCryptoState(ReceiveCryptoState&& other) noexcept {
    std::lock_guard lock(other.mutex_);
    key_ = std::move(other.key_);
    replayWindow_ = other.replayWindow_;
}

ReceiveCryptoState& ReceiveCryptoState::operator=(ReceiveCryptoState&& other) noexcept {
    if (this != &other) {
        std::scoped_lock lock(mutex_, other.mutex_);
        key_ = std::move(other.key_);
        replayWindow_ = other.replayWindow_;
    }
    return *this;
}

Result<std::vector<std::byte>> ReceiveCryptoState::decrypt(
    const EncryptedPayload& payload,
    std::span<const std::byte> aad,
    const ICryptoProvider&    crypto) {
    std::lock_guard lock(mutex_);

    // Check replay window before attempting decryption
    if (!replayWindow_.accept(payload.sequence)) {
        return std::unexpected(Error::make(
            ErrorCode::ReplayDetected,
            "Received replayed or expired sequence: " + std::to_string(payload.sequence)
        ));
    }

    auto decrypted = crypto.decrypt(key_, payload, aad);
    if (!decrypted.has_value()) {
        return decrypted;
    }

    // Advance replay window upon successful decryption
    replayWindow_.advance(payload.sequence);
    return decrypted;
}

void ReceiveCryptoState::rotateKey(SessionKey newKey) noexcept {
    std::lock_guard lock(mutex_);
    key_ = std::move(newKey);
    replayWindow_ = ReplayWindow{};
}

}  // namespace p2p
