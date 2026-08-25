// src/p2p/infrastructure/persistence/SqliteIdentityRepository.cpp

#include "p2p/infrastructure/persistence/SqliteIdentityRepository.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

Result<void> SqliteIdentityRepository::save(const KeyPair& keys) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("INSERT OR REPLACE INTO identities (peer_id, public_key, private_key) VALUES (?, ?, ?);");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    const auto& id = keys.identity();
    (void)stmt.bindBlob(1, id.peerId.value.data(), id.peerId.value.size());
    (void)stmt.bindBlob(2, id.publicKey.value.data(), id.publicKey.value.size());
    (void)stmt.bindBlob(3, keys.privateKeyBytes().data(), keys.privateKeyBytes().size());

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<KeyPair> SqliteIdentityRepository::load() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("SELECT peer_id, public_key, private_key FROM identities LIMIT 1;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    auto stepRes = stmt.step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "No identity found in database"));
    }

    sqlite3_stmt* raw = stmt.get();
    const auto* peerIdBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
    int peerIdBytes = sqlite3_column_bytes(raw, 0);

    const auto* pubKeyBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 1));
    int pubKeyBytes = sqlite3_column_bytes(raw, 1);

    const auto* privKeyBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 2));
    int privKeyBytes = sqlite3_column_bytes(raw, 2);

    if (peerIdBytes != 20 || pubKeyBytes != 32 || privKeyBytes != 64) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "Corrupted identity keys in DB"));
    }

    PeerId peerId;
    std::copy_n(peerIdBlob, 20, peerId.value.begin());

    PublicKey pubKey;
    std::copy_n(pubKeyBlob, 32, pubKey.value.begin());

    std::array<std::byte, 64> privKey{};
    std::copy_n(privKeyBlob, 64, privKey.begin());

    pool_->release(std::move(conn));
    return KeyPair{NodeIdentity{peerId, pubKey}, privKey};
}

bool SqliteIdentityRepository::exists() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return false;
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("SELECT 1 FROM identities LIMIT 1;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return false;
    }

    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    return stepRes.has_value() && *stepRes;
}

}  // namespace p2p
