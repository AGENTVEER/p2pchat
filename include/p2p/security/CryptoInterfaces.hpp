#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include <array>
#include <vector>
#include <span>

namespace p2p::security {

struct SessionKey {
    std::array<uint8_t, 32> keyBytes{};
    std::array<uint8_t, 4> noncePrefix{};

    [[nodiscard]] constexpr bool operator==(const SessionKey& other) const noexcept = default;
};

struct EncryptedPayload {
    std::vector<uint8_t> ciphertext;
    std::array<uint8_t, 12> nonce{};
    std::array<uint8_t, 16> authTag{};
};

class ISigner {
public:
    virtual ~ISigner() = default;
    virtual std::array<uint8_t, 64> sign(std::span<const uint8_t> data) = 0;
    virtual bool verify(std::span<const uint8_t> data, 
                        std::span<const uint8_t, 64> sig, 
                        const common::PublicKey& pubKey) = 0;
};

class IKeyExchange {
public:
    virtual ~IKeyExchange() = default;
    virtual std::array<uint8_t, 32> computeShared(const common::PublicKey& peerPub) = 0;
    virtual common::PublicKey getPublicKey() const = 0;
};

class IKeyDerivation {
public:
    virtual ~IKeyDerivation() = default;
    virtual SessionKey derive(std::span<const uint8_t, 32> sharedSecret, std::string_view info) = 0;
};

class ICryptoProvider {
public:
    virtual ~ICryptoProvider() = default;
    virtual EncryptedPayload encrypt(std::span<const uint8_t, 32> key,
                                    std::span<const uint8_t, 12> nonce,
                                    std::span<const uint8_t> plaintext,
                                    std::span<const uint8_t> aad) = 0;
    virtual common::Result<std::vector<uint8_t>> decrypt(
        std::span<const uint8_t, 32> key,
        std::span<const uint8_t, 12> nonce,
        std::span<const uint8_t> ciphertext,
        std::span<const uint8_t, 16> authTag,
        std::span<const uint8_t> aad) = 0;
};

} // namespace p2p::security
