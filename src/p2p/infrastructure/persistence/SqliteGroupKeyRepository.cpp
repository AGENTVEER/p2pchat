// src/p2p/infrastructure/persistence/SqliteGroupKeyRepository.cpp

#include "p2p/infrastructure/persistence/SqliteGroupKeyRepository.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

Result<void> SqliteGroupKeyRepository::save(const GroupKey& key) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO group_keys (group_id, version, key_bytes, created_at) VALUES (?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, key.groupId().value.data(), key.groupId().value.size());
    (void)stmt.bindInt(2, key.version());
    (void)stmt.bindBlob(3, key.keyBytes().data(), key.keyBytes().size());
    (void)stmt.bindInt64(4, key.createdAt().epochMs);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<GroupKey> SqliteGroupKeyRepository::getLatest(const GroupId& groupId) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT group_id, version, key_bytes, created_at FROM group_keys "
        "WHERE group_id = ? ORDER BY version DESC LIMIT 1;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, groupId.value.data(), groupId.value.size());
    auto stepRes = stmtRes->step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "No group key found"));
    }

    sqlite3_stmt* raw = stmtRes->get();
    int version = sqlite3_column_int(raw, 1);
    const auto* kBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 2));
    std::array<std::byte, 32> kBytes{};
    std::copy_n(kBlob, 32, kBytes.begin());
    Timestamp ts{sqlite3_column_int64(raw, 3)};

    pool_->release(std::move(conn));
    return GroupKey{groupId, kBytes, version, ts};
}

Result<GroupKey> SqliteGroupKeyRepository::getByVersion(const GroupId& groupId, int version) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT group_id, version, key_bytes, created_at FROM group_keys "
        "WHERE group_id = ? AND version = ?;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, groupId.value.data(), groupId.value.size());
    (void)stmtRes->bindInt(2, version);
    auto stepRes = stmtRes->step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "Group key version not found"));
    }

    sqlite3_stmt* raw = stmtRes->get();
    const auto* kBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 2));
    std::array<std::byte, 32> kBytes{};
    std::copy_n(kBlob, 32, kBytes.begin());
    Timestamp ts{sqlite3_column_int64(raw, 3)};

    pool_->release(std::move(conn));
    return GroupKey{groupId, kBytes, version, ts};
}

Result<std::vector<GroupKey>> SqliteGroupKeyRepository::listVersions(const GroupId& groupId) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT group_id, version, key_bytes, created_at FROM group_keys "
        "WHERE group_id = ? ORDER BY version ASC;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, groupId.value.data(), groupId.value.size());

    std::vector<GroupKey> list;
    auto& stmt = *stmtRes;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;

        sqlite3_stmt* raw = stmt.get();
        int version = sqlite3_column_int(raw, 1);
        const auto* kBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 2));
        std::array<std::byte, 32> kBytes{};
        std::copy_n(kBlob, 32, kBytes.begin());
        Timestamp ts{sqlite3_column_int64(raw, 3)};
        list.emplace_back(groupId, kBytes, version, ts);
    }

    pool_->release(std::move(conn));
    return list;
}

}  // namespace p2p
