// src/p2p/infrastructure/persistence/SqliteGroupRepository.cpp

#include "p2p/infrastructure/persistence/SqliteGroupRepository.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

Result<void> SqliteGroupRepository::save(const Group& grp) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO groups (group_id, name, owner_id, key_version) VALUES (?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, grp.groupId.value.data(), grp.groupId.value.size());
    (void)stmt.bindText(2, grp.name);
    (void)stmt.bindBlob(3, grp.owner.value.data(), grp.owner.value.size());
    (void)stmt.bindInt(4, grp.keyVersion);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<Group> SqliteGroupRepository::getById(const GroupId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("SELECT group_id, name, owner_id, key_version FROM groups WHERE group_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, id.value.data(), id.value.size());
    auto stepRes = stmtRes->step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "Group not found"));
    }

    sqlite3_stmt* raw = stmtRes->get();
    Group grp;
    const auto* idBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
    std::copy_n(idBlob, 16, grp.groupId.value.begin());

    const auto* nameText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 1));
    if (nameText) grp.name = nameText;

    const auto* ownerBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 2));
    std::copy_n(ownerBlob, 20, grp.owner.value.begin());

    grp.keyVersion = sqlite3_column_int(raw, 3);
    pool_->release(std::move(conn));
    return grp;
}

Result<void> SqliteGroupRepository::addMember(const GroupId& groupId, const GroupMember& member) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO group_members (group_id, peer_id, role, joined_at) VALUES (?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, groupId.value.data(), groupId.value.size());
    (void)stmt.bindBlob(2, member.peerId.value.data(), member.peerId.value.size());
    (void)stmt.bindInt(3, static_cast<int>(member.role));
    (void)stmt.bindInt64(4, member.joinedAt.epochMs);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<void> SqliteGroupRepository::removeMember(const GroupId& groupId, const PeerId& peerId) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM group_members WHERE group_id = ? AND peer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, groupId.value.data(), groupId.value.size());
    (void)stmtRes->bindBlob(2, peerId.value.data(), peerId.value.size());

    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<std::vector<GroupMember>> SqliteGroupRepository::listMembers(const GroupId& groupId) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("SELECT peer_id, role, joined_at FROM group_members WHERE group_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, groupId.value.data(), groupId.value.size());

    std::vector<GroupMember> members;
    auto& stmt = *stmtRes;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;

        sqlite3_stmt* raw = stmt.get();
        GroupMember m;
        const auto* pBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
        std::copy_n(pBlob, 20, m.peerId.value.begin());
        m.role = static_cast<GroupRole>(sqlite3_column_int(raw, 1));
        m.joinedAt = Timestamp{sqlite3_column_int64(raw, 2)};
        members.push_back(m);
    }

    pool_->release(std::move(conn));
    return members;
}

Result<void> SqliteGroupRepository::updateKeyVersion(const GroupId& groupId, int version) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("UPDATE groups SET key_version = ? WHERE group_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt(1, version);
    (void)stmtRes->bindBlob(2, groupId.value.data(), groupId.value.size());

    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

}  // namespace p2p
