// src/p2p/infrastructure/persistence/SqliteMessageRepository.cpp

#include "p2p/infrastructure/persistence/SqliteMessageRepository.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

namespace {

Message parseMessageRow(sqlite3_stmt* raw) {
    Message msg;
    const auto* msgIdBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
    std::copy_n(msgIdBlob, 16, msg.messageId.value.begin());

    const auto* convIdBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 1));
    std::copy_n(convIdBlob, 16, msg.conversationId.value.begin());

    const auto* senderBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 2));
    std::copy_n(senderBlob, 20, msg.sender.value.begin());

    const auto* contentText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 3));
    if (contentText) msg.content.text = contentText;

    msg.timestamp = Timestamp{sqlite3_column_int64(raw, 4)};
    return msg;
}

}  // namespace

Result<void> SqliteMessageRepository::save(const Message& msg) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO messages (message_id, conversation_id, sender_id, content_text, timestamp) "
        "VALUES (?, ?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, msg.messageId.value.data(), msg.messageId.value.size());
    (void)stmt.bindBlob(2, msg.conversationId.value.data(), msg.conversationId.value.size());
    (void)stmt.bindBlob(3, msg.sender.value.data(), msg.sender.value.size());
    (void)stmt.bindText(4, msg.content.text);
    (void)stmt.bindInt64(5, msg.timestamp.epochMs);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<Message> SqliteMessageRepository::getById(const MessageId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT message_id, conversation_id, sender_id, content_text, timestamp "
        "FROM messages WHERE message_id = ?;"
    );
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
        return std::unexpected(Error::make(ErrorCode::NotFound, "Message not found"));
    }

    Message msg = parseMessageRow(stmtRes->get());
    pool_->release(std::move(conn));
    return msg;
}

Result<std::vector<Message>> SqliteMessageRepository::listByConversation(
    const ConversationId& convId, int limit, int offset) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT message_id, conversation_id, sender_id, content_text, timestamp "
        "FROM messages WHERE conversation_id = ? ORDER BY timestamp DESC LIMIT ? OFFSET ?;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, convId.value.data(), convId.value.size());
    (void)stmt.bindInt(2, limit);
    (void)stmt.bindInt(3, offset);

    std::vector<Message> messages;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;
        messages.push_back(parseMessageRow(stmt.get()));
    }

    pool_->release(std::move(conn));
    return messages;
}

Result<void> SqliteMessageRepository::updateStatus(
    const MessageId& msgId, const PeerId& peerId, DeliveryState status) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO message_delivery_states (message_id, peer_id, delivery_state, updated_at) "
        "VALUES (?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, msgId.value.data(), msgId.value.size());
    (void)stmt.bindBlob(2, peerId.value.data(), peerId.value.size());
    (void)stmt.bindInt(3, static_cast<int>(status));
    (void)stmt.bindInt64(4, Timestamp::now().epochMs);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<int> SqliteMessageRepository::deleteExpired(std::int64_t beforeMs) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM messages WHERE timestamp < ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt64(1, beforeMs);
    auto stepRes = stmtRes->step();
    int changes = sqlite3_changes(conn->get());
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return changes;
}

}  // namespace p2p
