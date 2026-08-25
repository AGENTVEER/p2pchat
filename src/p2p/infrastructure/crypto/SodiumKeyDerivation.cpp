// src/p2p/infrastructure/crypto/SodiumKeyDerivation.cpp

#include "p2p/infrastructure/crypto/SodiumKeyDerivation.hpp"
#include "p2p/common/Error.hpp"

#include <sodium.h>

namespace p2p {

Result<SessionKey> SodiumKeyDerivation::derive(
    std::span<const std::byte> sharedSecret,
    std::string_view           info) const {
    if (sharedSecret.size() < 32) {
        return std::unexpected(Error::make(ErrorCode::InvalidArgument, "Shared secret must be at least 32 bytes for KDF"));
    }

    // We derive 36 bytes total: 32 bytes for key + 4 bytes for nonce prefix
    std::array<std::byte, 36> derivedBytes{};

    // Use crypto_generichash_blake2b_salt_personal for secure KDF derivation
    crypto_generichash_blake2b_state state;
    crypto_generichash_blake2b_init_salt_personal(
        &state,
        reinterpret_cast<const unsigned char*>(sharedSecret.data()),
        sharedSecret.size(),
        derivedBytes.size(),
        nullptr,
        reinterpret_cast<const unsigned char*>(info.data())
    );

    crypto_generichash_blake2b_update(
        &state,
        reinterpret_cast<const unsigned char*>(sharedSecret.data()),
        sharedSecret.size()
    );

    crypto_generichash_blake2b_final(
        &state,
        reinterpret_cast<unsigned char*>(derivedBytes.data()),
        derivedBytes.size()
    );

    std::array<std::byte, 32> key{};
    std::copy_n(derivedBytes.begin(), 32, key.begin());

    std::array<std::byte, 4> prefix{};
    std::copy_n(derivedBytes.begin() + 32, 4, prefix.begin());

    sodium_memzero(derivedBytes.data(), derivedBytes.size());

    return SessionKey{key, prefix};
}

}  // namespace p2p
