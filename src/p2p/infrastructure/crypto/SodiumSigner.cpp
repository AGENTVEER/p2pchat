// src/p2p/infrastructure/crypto/SodiumSigner.cpp

#include "p2p/infrastructure/crypto/SodiumSigner.hpp"

#include <sodium.h>
#include <algorithm>

namespace p2p {

SodiumSigner::SodiumSigner(const KeyPair& keyPair) noexcept {
    if (sodium_init() < 0) {
        // libsodium init
    }
    std::copy_n(keyPair.privateKeyBytes().data(), 64, privateKeyBytes_.begin());
}

std::vector<std::byte> SodiumSigner::sign(std::span<const std::byte> data) const {
    std::vector<std::byte> sig(crypto_sign_BYTES);
    unsigned long long sigLen = 0;

    crypto_sign_detached(
        reinterpret_cast<unsigned char*>(sig.data()),
        &sigLen,
        reinterpret_cast<const unsigned char*>(data.data()),
        data.size(),
        reinterpret_cast<const unsigned char*>(privateKeyBytes_.data())
    );

    sig.resize(sigLen);
    return sig;
}

bool SodiumSigner::verify(
    std::span<const std::byte> data,
    std::span<const std::byte> signature,
    const PublicKey&           pubKey) const {
    return verifyStatic(data, signature, pubKey);
}

bool SodiumSigner::verifyStatic(
    std::span<const std::byte> data,
    std::span<const std::byte> signature,
    const PublicKey&           pubKey) noexcept {
    if (signature.size() != crypto_sign_BYTES) {
        return false;
    }

    return crypto_sign_verify_detached(
        reinterpret_cast<const unsigned char*>(signature.data()),
        reinterpret_cast<const unsigned char*>(data.data()),
        data.size(),
        reinterpret_cast<const unsigned char*>(pubKey.value.data())
    ) == 0;
}

}  // namespace p2p
