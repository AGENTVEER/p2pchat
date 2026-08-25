// src/p2p/application/group/GroupKeyManager.cpp

#include "p2p/application/group/GroupKeyManager.hpp"
#include "p2p/common/Error.hpp"

#include <sodium.h>

namespace p2p {

Result<GroupKey> GroupKeyManager::create(const GroupId& groupId) {
    std::array<std::byte, 32> keyBytes{};
    randombytes_buf(keyBytes.data(), keyBytes.size());

    GroupKey key{groupId, keyBytes, 1, Timestamp::now()};
    auto saveRes = keyRepo_->save(key);
    if (!saveRes.has_value()) {
        return std::unexpected(saveRes.error());
    }
    return key;
}

Result<GroupKey> GroupKeyManager::rotate(const GroupId& groupId) {
    auto currentRes = current(groupId);
    int nextVersion = 1;
    if (currentRes.has_value()) {
        nextVersion = currentRes->version() + 1;
    }

    std::array<std::byte, 32> keyBytes{};
    randombytes_buf(keyBytes.data(), keyBytes.size());

    GroupKey key{groupId, keyBytes, nextVersion, Timestamp::now()};
    auto saveRes = keyRepo_->save(key);
    if (!saveRes.has_value()) {
        return std::unexpected(saveRes.error());
    }
    return key;
}

Result<GroupKey> GroupKeyManager::current(const GroupId& groupId) {
    return keyRepo_->getLatest(groupId);
}

Result<std::vector<std::byte>> GroupKeyManager::encryptPayload(
    const GroupId&             groupId,
    std::span<const std::byte> payload) {
    auto keyRes = current(groupId);
    if (!keyRes.has_value()) {
        return std::unexpected(keyRes.error());
    }

    std::array<std::byte, crypto_secretbox_NONCEBYTES> nonce{};
    randombytes_buf(nonce.data(), nonce.size());

    std::vector<std::byte> ciphertext(crypto_secretbox_NONCEBYTES + payload.size() + crypto_secretbox_MACBYTES);
    std::copy_n(nonce.begin(), crypto_secretbox_NONCEBYTES, ciphertext.begin());

    int rc = crypto_secretbox_easy(
        reinterpret_cast<unsigned char*>(ciphertext.data() + crypto_secretbox_NONCEBYTES),
        reinterpret_cast<const unsigned char*>(payload.data()),
        payload.size(),
        reinterpret_cast<const unsigned char*>(nonce.data()),
        reinterpret_cast<const unsigned char*>(keyRes->keyBytes().data())
    );

    if (rc != 0) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "Group payload encryption failed"));
    }

    return ciphertext;
}

Result<std::vector<std::byte>> GroupKeyManager::decryptPayload(
    const GroupId&             groupId,
    std::span<const std::byte> ciphertext,
    int                        version) {
    if (ciphertext.size() < crypto_secretbox_NONCEBYTES + crypto_secretbox_MACBYTES) {
        return std::unexpected(Error::make(ErrorCode::CryptoFailure, "Ciphertext too short"));
    }

    Result<GroupKey> keyRes = (version > 0) ? keyRepo_->getByVersion(groupId, version) : current(groupId);
    if (!keyRes.has_value()) {
        return std::unexpected(keyRes.error());
    }

    std::array<std::byte, crypto_secretbox_NONCEBYTES> nonce{};
    std::copy_n(ciphertext.begin(), crypto_secretbox_NONCEBYTES, nonce.begin());

    const auto cipherData = ciphertext.subspan(crypto_secretbox_NONCEBYTES);
    std::vector<std::byte> plaintext(cipherData.size() - crypto_secretbox_MACBYTES);

    int rc = crypto_secretbox_open_easy(
        reinterpret_cast<unsigned char*>(plaintext.data()),
        reinterpret_cast<const unsigned char*>(cipherData.data()),
        cipherData.size(),
        reinterpret_cast<const unsigned char*>(nonce.data()),
        reinterpret_cast<const unsigned char*>(keyRes->keyBytes().data())
    );

    if (rc != 0) {
        return std::unexpected(Error::make(ErrorCode::AuthenticationFailed, "Group payload authentication failed"));
    }

    return plaintext;
}

}  // namespace p2p
