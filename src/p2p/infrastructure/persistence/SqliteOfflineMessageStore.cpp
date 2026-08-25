// src/p2p/infrastructure/persistence/SqliteOfflineMessageStore.cpp

#include "p2p/infrastructure/persistence/SqliteOfflineMessageStore.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

#include <sqlite3.h>

namespace p2p {

Result<void> SqliteOfflineMessageStore::store(const PeerId& target, const MessageEnvelope& envelope) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT INTO offline_messages (peer_id, message_id, payload, stored_at, expires_at) "
        "VALUES (?, ?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto encodedEnv = ProtoConverter::serializeEnvelope(envelope);
    if (!encodedEnv.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(encodedEnv.error());
    }

    constexpr std::int64_t DEFAULT_TTL_MS = 7 * 24 * 60 * 60 * 1000LL; // 7 days
    const auto now = Timestamp::now().epochMs;

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, target.value.data(), target.value.size());
    (void)stmt.bindBlob(2, envelope.messageId.value.data(), envelope.messageId.value.size());
    (void)stmt.bindBlob(3, encodedEnv->data(), encodedEnv->size());
    (void)stmt.bindInt64(4, now);
    (void)stmt.bindInt64(5, now + DEFAULT_TTL_MS);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<std::vector<MessageEnvelope>> SqliteOfflineMessageStore::retrieve(const PeerId& peerId) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT payload FROM offline_messages WHERE peer_id = ? ORDER BY stored_at ASC;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, peerId.value.data(), peerId.value.size());

    std::vector<MessageEnvelope> envelopes;
    auto& stmt = *stmtRes;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;

        const auto* rawBlob = static_cast<const std::byte*>(sqlite3_column_blob(stmt.get(), 0));
        int len = sqlite3_column_bytes(stmt.get(), 0);
        if (rawBlob && len > 0) {
            auto envRes = ProtoConverter::deserializeEnvelope(std::span<const std::byte>(rawBlob, static_cast<std::size_t>(len)));
            if (envRes.has_value()) {
                envelopes.push_back(std::move(*envRes));
            }
        }
    }

    pool_->release(std::move(conn));
    return envelopes;
}

Result<void> SqliteOfflineMessageStore::deleteForPeer(const PeerId& peerId) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM offline_messages WHERE peer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, peerId.value.data(), peerId.value.size());
    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<int> SqliteOfflineMessageStore::deleteExpired(std::int64_t nowMs) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM offline_messages WHERE expires_at <= ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt64(1, nowMs);
    auto stepRes = stmtRes->step();
    int changes = sqlite3_changes(conn->get());
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return changes;
}

}  // namespace p2p
