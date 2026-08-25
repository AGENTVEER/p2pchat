// src/p2p/infrastructure/crypto/SodiumKeyExchange.cpp

#include "p2p/infrastructure/crypto/SodiumKeyExchange.hpp"
#include "p2p/common/Error.hpp"

#include <sodium.h>

namespace p2p {

SodiumKeyExchange::SodiumKeyExchange() {
    if (sodium_init() < 0) {
        // init
    }
    crypto_box_keypair(
        reinterpret_cast<unsigned char*>(publicKey_.value.data()),
        reinterpret_cast<unsigned char*>(privateKey_.data())
    );
}

SodiumKeyExchange::~SodiumKeyExchange() noexcept {
    sodium_memzero(privateKey_.data(), privateKey_.size());
}

SodiumKeyExchange::SodiumKeyExchange(SodiumKeyExchange&& other) noexcept
    : publicKey_{other.publicKey_}, privateKey_{other.privateKey_} {
    sodium_memzero(other.privateKey_.data(), other.privateKey_.size());
}

SodiumKeyExchange& SodiumKeyExchange::operator=(SodiumKeyExchange&& other) noexcept {
    if (this != &other) {
        sodium_memzero(privateKey_.data(), privateKey_.size());
        publicKey_ = other.publicKey_;
        privateKey_ = other.privateKey_;
        sodium_memzero(other.privateKey_.data(), other.privateKey_.size());
    }
    return *this;
}

Result<std::array<std::byte, IKeyExchange::SHARED_SECRET_SIZE>> SodiumKeyExchange::computeShared(
    const PublicKey& peerPublicKey) const {
    std::array<std::byte, SHARED_SECRET_SIZE> shared{};

    if (crypto_scalarmult(
            reinterpret_cast<unsigned char*>(shared.data()),
            reinterpret_cast<const unsigned char*>(privateKey_.data()),
            reinterpret_cast<const unsigned char*>(peerPublicKey.value.data())) != 0) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "X25519 scalarmult shared secret computation failed"));
    }

    return shared;
}

}  // namespace p2p
