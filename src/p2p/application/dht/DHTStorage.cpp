// src/p2p/application/dht/DHTStorage.cpp

#include "p2p/application/dht/DHTStorage.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

DHTStorage::DHTStorage(
    std::shared_ptr<DatabaseConnectionPool> pool,
    std::shared_ptr<StorageQuotaManager>    quotaManager) noexcept
    : pool_{std::move(pool)}, quotaManager_{std::move(quotaManager)} {}

Result<void> DHTStorage::put(const DHTRecord& record, const PeerId& publisherId) {
    if (quotaManager_ && !quotaManager_->checkQuota(publisherId, record.payload.size())) {
        return std::unexpected(Error::make(ErrorCode::DhtQuotaExceeded, "DHT storage quota exceeded for publisher"));
    }

    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO dht_records (key_id, payload, stored_at, expires_at, publisher_signature) "
        "VALUES (?, ?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, record.key.value.data(), record.key.value.size());
    (void)stmt.bindBlob(2, record.payload.data(), record.payload.size());
    (void)stmt.bindInt64(3, record.storedAt.epochMs);
    (void)stmt.bindInt64(4, record.expiresAt.epochMs);
    (void)stmt.bindBlob(5, record.publisherSignature.data(), record.publisherSignature.size());

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());

    if (quotaManager_) {
        quotaManager_->addUsage(publisherId, record.payload.size());
    }
    return {};
}

Result<DHTRecord> DHTStorage::get(const PeerId& key) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT key_id, payload, stored_at, expires_at, publisher_signature "
        "FROM dht_records WHERE key_id = ?;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, key.value.data(), key.value.size());
    auto stepRes = stmtRes->step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "DHT record not found"));
    }

    sqlite3_stmt* raw = stmtRes->get();
    DHTRecord rec;
    rec.key = key;

    const auto* payloadBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 1));
    int payloadBytes = sqlite3_column_bytes(raw, 1);
    if (payloadBlob && payloadBytes > 0) {
        rec.payload.assign(payloadBlob, payloadBlob + payloadBytes);
    }

    rec.storedAt = Timestamp{sqlite3_column_int64(raw, 2)};
    rec.expiresAt = Timestamp{sqlite3_column_int64(raw, 3)};

    const auto* sigBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 4));
    int sigBytes = sqlite3_column_bytes(raw, 4);
    if (sigBlob && sigBytes > 0) {
        rec.publisherSignature.assign(sigBlob, sigBlob + sigBytes);
    }

    pool_->release(std::move(conn));

    if (rec.isExpired()) {
        return std::unexpected(Error::make(ErrorCode::DhtRecordExpired, "DHT record has expired"));
    }

    return rec;
}

Result<void> DHTStorage::remove(const PeerId& key) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM dht_records WHERE key_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, key.value.data(), key.value.size());
    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<int> DHTStorage::cleanExpired() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM dht_records WHERE expires_at <= ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt64(1, Timestamp::now().epochMs);
    auto stepRes = stmtRes->step();
    int changes = sqlite3_changes(conn->get());
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return changes;
}

}  // namespace p2p
