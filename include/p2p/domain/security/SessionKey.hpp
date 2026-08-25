#pragma once

// include/p2p/domain/security/SessionKey.hpp

#include <array>
#include <cstddef>
#include <cstring>

namespace p2p {

/// Symmetric session key used for AEAD encryption.
/// Both the key and nonce prefix must be zeroized on destruction.
///
/// SECURITY: Never log keyBytes.
class SessionKey {
public:
    static constexpr std::size_t KEY_SIZE   = 32;
    static constexpr std::size_t PREFIX_SIZE = 4;

    SessionKey() noexcept = default;

    SessionKey(std::array<std::byte, KEY_SIZE>    key,
               std::array<std::byte, PREFIX_SIZE> prefix) noexcept
        : keyBytes_{key}, noncePrefix_{prefix} {}

    ~SessionKey() noexcept {
        volatile std::byte* p = keyBytes_.data();
        for (std::size_t i = 0; i < KEY_SIZE; ++i) p[i] = std::byte{0};
    }

    // Non-copyable
    SessionKey(const SessionKey&) = delete;
    SessionKey& operator=(const SessionKey&) = delete;

    SessionKey(SessionKey&& o) noexcept : keyBytes_{o.keyBytes_}, noncePrefix_{o.noncePrefix_} {
        volatile std::byte* p = o.keyBytes_.data();
        for (std::size_t i = 0; i < KEY_SIZE; ++i) p[i] = std::byte{0};
    }

    SessionKey& operator=(SessionKey&& o) noexcept {
        if (this != &o) {
            keyBytes_    = o.keyBytes_;
            noncePrefix_ = o.noncePrefix_;
            volatile std::byte* p = o.keyBytes_.data();
            for (std::size_t i = 0; i < KEY_SIZE; ++i) p[i] = std::byte{0};
        }
        return *this;
    }

    [[nodiscard]] const std::array<std::byte, KEY_SIZE>&   keyBytes()    const noexcept { return keyBytes_; }
    [[nodiscard]] const std::array<std::byte, PREFIX_SIZE>& noncePrefix() const noexcept { return noncePrefix_; }

    [[nodiscard]] bool isNull() const noexcept {
        for (auto b : keyBytes_) if (b != std::byte{0}) return false;
        return true;
    }

private:
    std::array<std::byte, KEY_SIZE>    keyBytes_{};
    std::array<std::byte, PREFIX_SIZE> noncePrefix_{};
};

}  // namespace p2p
