// src/p2p/domain/security/SendCryptoState.cpp

#include "p2p/domain/security/SendCryptoState.hpp"

namespace p2p {

SendCryptoState::SendCryptoState(SessionKey key) noexcept
    : key_{std::move(key)} {}

SendCryptoState::SendCryptoState(SendCryptoState&& other) noexcept {
    std::lock_guard lock(other.mutex_);
    key_ = std::move(other.key_);
    sequence_ = other.sequence_;
}

SendCryptoState& SendCryptoState::operator=(SendCryptoState&& other) noexcept {
    if (this != &other) {
        std::scoped_lock lock(mutex_, other.mutex_);
        key_ = std::move(other.key_);
        sequence_ = other.sequence_;
    }
    return *this;
}

std::uint64_t SendCryptoState::nextSequence() noexcept {
    std::lock_guard lock(mutex_);
    return sequence_++;
}

std::uint64_t SendCryptoState::currentSequence() const noexcept {
    std::lock_guard lock(mutex_);
    return sequence_;
}

Result<EncryptedPayload> SendCryptoState::encrypt(
    std::span<const std::byte> plaintext,
    std::span<const std::byte> aad,
    const ICryptoProvider&    crypto) {
    std::lock_guard lock(mutex_);
    const auto seq = sequence_++;
    return crypto.encrypt(key_, seq, plaintext, aad);
}

void SendCryptoState::rotateKey(SessionKey newKey) noexcept {
    std::lock_guard lock(mutex_);
    key_ = std::move(newKey);
    sequence_ = 0;
}

}  // namespace p2p
