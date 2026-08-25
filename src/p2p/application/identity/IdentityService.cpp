// src/p2p/application/identity/IdentityService.cpp

#include "p2p/application/identity/IdentityService.hpp"
#include "p2p/common/Error.hpp"

#include <sodium.h>

namespace p2p {

IdentityService::IdentityService(
    std::shared_ptr<IIdentityRepository> repo,
    std::shared_ptr<ISigner>            signer) noexcept
    : repo_{std::move(repo)}, signer_{std::move(signer)} {}

KeyPair IdentityService::generateNewKeyPair() {
    if (sodium_init() < 0) {}

    PublicKey pk;
    std::array<std::byte, 64> sk{};
    crypto_sign_keypair(
        reinterpret_cast<unsigned char*>(pk.value.data()),
        reinterpret_cast<unsigned char*>(sk.data())
    );

    // Derive PeerId = SHA-1(PublicKey)
    std::array<std::byte, 20> peerIdBytes{};
    crypto_hash_sha256_state state;
    crypto_hash_sha256_init(&state);
    crypto_hash_sha256_update(&state, reinterpret_cast<const unsigned char*>(pk.value.data()), 32);
    std::array<unsigned char, 32> sha256Out;
    crypto_hash_sha256_final(&state, sha256Out.data());
    std::copy_n(reinterpret_cast<const std::byte*>(sha256Out.data()), 20, peerIdBytes.begin());

    PeerId peerId{peerIdBytes};
    return KeyPair{NodeIdentity{peerId, pk}, sk};
}

Result<NodeIdentity> IdentityService::initialize() {
    std::lock_guard lock(mutex_);
    if (repo_->exists()) {
        auto loadRes = repo_->load();
        if (!loadRes.has_value()) return std::unexpected(loadRes.error());
        cachedKeys_ = std::move(*loadRes);
        return cachedKeys_->identity();
    }

    auto keys = generateNewKeyPair();
    auto saveRes = repo_->save(keys);
    if (!saveRes.has_value()) return std::unexpected(saveRes.error());

    cachedKeys_ = std::move(keys);
    return cachedKeys_->identity();
}

Result<NodeIdentity> IdentityService::identity() const {
    std::lock_guard lock(mutex_);
    if (!cachedKeys_.has_value()) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Identity not initialized"));
    }
    return cachedKeys_->identity();
}

Result<KeyPair> IdentityService::keyPair() const {
    std::lock_guard lock(mutex_);
    if (!cachedKeys_.has_value()) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Identity not initialized"));
    }
    return KeyPair{cachedKeys_->identity(), cachedKeys_->privateKeyBytes()};
}

}  // namespace p2p
