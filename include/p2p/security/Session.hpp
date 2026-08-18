#pragma once

#include "p2p/security/CryptoInterfaces.hpp"
#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/common/utilities/SecureMemory.hpp"
#include <mutex>
#include <memory>
#include <atomic>
#include <cstring>

namespace p2p::security {

class ReplayWindow {
public:
    ReplayWindow() = default;

    bool accept(uint64_t sequence) {
        if (sequence > highestSeq_) {
            return true;
        }
        if (highestSeq_ - sequence >= 64) {
            return false; // Packet too old
        }
        const uint64_t bit = 1ULL << (highestSeq_ - sequence);
        return (windowBits_ & bit) == 0;
    }

    void advance(uint64_t sequence) {
        if (sequence > highestSeq_) {
            const uint64_t diff = sequence - highestSeq_;
            if (diff >= 64) {
                windowBits_ = 1ULL;
            } else {
                windowBits_ = (windowBits_ << diff) | 1ULL;
            }
            highestSeq_ = sequence;
        } else {
            const uint64_t bit = 1ULL << (highestSeq_ - sequence);
            windowBits_ |= bit;
        }
    }

private:
    uint64_t highestSeq_{0};
    uint64_t windowBits_{0};
};

class SendCryptoState {
public:
    explicit SendCryptoState(SessionKey key) : key_(key), sequence_(0) {}

    uint64_t nextSequence() noexcept {
        return sequence_++;
    }

    EncryptedPayload encrypt(std::span<const uint8_t> plaintext,
                            std::span<const uint8_t> aad,
                            ICryptoProvider& crypto) {
        const uint64_t seq = nextSequence();
        std::array<uint8_t, 12> nonce{};
        
        // 4 bytes prefix + 8 bytes big-endian sequence counter
        std::memcpy(nonce.data(), key_.noncePrefix.data(), 4);
        for (int i = 0; i < 8; ++i) {
            nonce[11 - i] = static_cast<uint8_t>((seq >> (i * 8)) & 0xFF);
        }

        return crypto.encrypt(key_.keyBytes, nonce, plaintext, aad);
    }

    void rotateKey(SessionKey newKey) {
        common::SecureMemory::wipe(key_.keyBytes.data(), key_.keyBytes.size());
        key_ = newKey;
        sequence_ = 0;
    }

    [[nodiscard]] uint64_t currentSequence() const noexcept {
        return sequence_;
    }

private:
    SessionKey key_;
    uint64_t sequence_{0};
};

class ReceiveCryptoState {
public:
    explicit ReceiveCryptoState(SessionKey key) : key_(key) {}

    common::Result<std::vector<uint8_t>> decrypt(
        const EncryptedPayload& payload,
        std::span<const uint8_t> aad,
        ICryptoProvider& crypto) {
        
        // Extract sequence from nonce (bytes 4..11)
        uint64_t seq = 0;
        for (int i = 0; i < 8; ++i) {
            seq = (seq << 8) | payload.nonce[4 + i];
        }

        if (!replayWindow_.accept(seq)) {
            return common::Error(common::ErrorCode::CryptoError, "Replay check failed: duplicate or out-of-order packet");
        }

        auto result = crypto.decrypt(key_.keyBytes, payload.nonce, payload.ciphertext, payload.authTag, aad);
        if (result.isOk()) {
            replayWindow_.advance(seq);
        }
        return result;
    }

    void rotateKey(SessionKey newKey) {
        common::SecureMemory::wipe(key_.keyBytes.data(), key_.keyBytes.size());
        key_ = newKey;
        replayWindow_ = ReplayWindow();
    }

private:
    SessionKey key_;
    ReplayWindow replayWindow_{};
};

class SecureSession {
public:
    SecureSession(common::SessionId sessionId,
                  common::PeerId peerId,
                  SessionKey sendKey,
                  SessionKey recvKey,
                  std::shared_ptr<ICryptoProvider> crypto,
                  std::shared_ptr<IKeyDerivation> kdf)
        : sessionId_(sessionId),
          peerId_(peerId),
          sendState_(sendKey),
          recvState_(recvKey),
          crypto_(std::move(crypto)),
          kdf_(std::move(kdf)) {}

    common::Result<EncryptedPayload> encrypt(std::span<const uint8_t> plaintext, std::span<const uint8_t> aad = {}) {
        std::lock_guard<std::mutex> lock(sendMutex_);
        if (sendState_.currentSequence() >= (1ULL << 32)) {
            return common::Error(common::ErrorCode::CryptoError, "Session key sequence exhausted. Rekey required.");
        }
        return sendState_.encrypt(plaintext, aad, *crypto_);
    }

    common::Result<std::vector<uint8_t>> decrypt(const EncryptedPayload& payload, std::span<const uint8_t> aad = {}) {
        std::lock_guard<std::mutex> lock(recvMutex_);
        return recvState_.decrypt(payload, aad, *crypto_);
    }

    common::Result<std::vector<uint8_t>> generateNextKeyParams() {
        std::lock_guard<std::mutex> lock(sendMutex_);
        // Generate pseudo-random 32 bytes next key parameter
        std::vector<uint8_t> nextParams(32);
        randombytes_buf(nextParams.data(), nextParams.size());
        return nextParams;
    }

    void applyRekey(std::span<const uint8_t> params) {
        if (params.size() < 32) return;
        
        std::array<uint8_t, 32> paramArray{};
        std::copy_n(params.begin(), 32, paramArray.begin());

        auto newSendKey = kdf_->derive(paramArray, "p2p_chat_rekey_send");
        auto newRecvKey = kdf_->derive(paramArray, "p2p_chat_rekey_recv");

        {
            std::lock_guard<std::mutex> lock(sendMutex_);
            sendState_.rotateKey(newSendKey);
        }
        {
            std::lock_guard<std::mutex> lock(recvMutex_);
            recvState_.rotateKey(newRecvKey);
        }
    }

    [[nodiscard]] const common::SessionId& sessionId() const noexcept { return sessionId_; }
    [[nodiscard]] const common::PeerId& peerId() const noexcept { return peerId_; }

private:
    common::SessionId sessionId_{};
    common::PeerId peerId_{};
    
    mutable std::mutex sendMutex_;
    SendCryptoState sendState_;

    mutable std::mutex recvMutex_;
    ReceiveCryptoState recvState_;

    std::shared_ptr<ICryptoProvider> crypto_;
    std::shared_ptr<IKeyDerivation> kdf_;
};

} // namespace p2p::security
