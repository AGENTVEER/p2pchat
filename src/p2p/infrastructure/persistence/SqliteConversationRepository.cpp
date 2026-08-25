// src/p2p/infrastructure/persistence/SqliteConversationRepository.cpp

#include "p2p/infrastructure/persistence/SqliteConversationRepository.hpp"
#include "p2p/common/Error.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <sqlite3.h>

namespace p2p {

namespace {

std::string participantsToJson(const std::vector<PeerId>& peers) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& p : peers) {
        arr.push_back(p.toHex());
    }
    return arr.dump();
}

std::vector<PeerId> jsonToParticipants(const std::string& str) {
    std::vector<PeerId> peers;
    try {
        auto arr = nlohmann::json::parse(str);
        if (arr.is_array()) {
            for (const auto& item : arr) {
                if (item.is_string()) {
                    peers.push_back(PeerId::fromHex(item.get<std::string>()));
                }
            }
        }
    } catch (...) {}
    return peers;
}

Conversation parseConversationRow(sqlite3_stmt* raw) {
    Conversation conv;
    const auto* idBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
    std::copy_n(idBlob, 16, conv.conversationId.value.begin());

    const auto* partsText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 1));
    if (partsText) conv.participants = jsonToParticipants(partsText);

    conv.createdAt = Timestamp{sqlite3_column_int64(raw, 2)};

    if (sqlite3_column_type(raw, 3) != SQLITE_NULL) {
        const auto* lastMsgBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 3));
        MessageId lastMsg;
        std::copy_n(lastMsgBlob, 16, lastMsg.value.begin());
        conv.lastMessageId = lastMsg;
    }

    return conv;
}

}  // namespace

Result<void> SqliteConversationRepository::save(const Conversation& conv) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO conversations (conversation_id, participants, created_at, last_message_id) "
        "VALUES (?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, conv.conversationId.value.data(), conv.conversationId.value.size());
    (void)stmt.bindText(2, participantsToJson(conv.participants));
    (void)stmt.bindInt64(3, conv.createdAt.epochMs);

    if (conv.lastMessageId.has_value()) {
        (void)stmt.bindBlob(4, conv.lastMessageId->value.data(), conv.lastMessageId->value.size());
    } else {
        (void)stmt.bindNull(4);
    }

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<Conversation> SqliteConversationRepository::getById(const ConversationId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT conversation_id, participants, created_at, last_message_id "
        "FROM conversations WHERE conversation_id = ?;"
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
        return std::unexpected(Error::make(ErrorCode::NotFound, "Conversation not found"));
    }

    Conversation conv = parseConversationRow(stmtRes->get());
    pool_->release(std::move(conn));
    return conv;
}

Result<Conversation> SqliteConversationRepository::findByParticipants(std::span<const PeerId> peers) {
    auto allRes = listAll();
    if (!allRes.has_value()) return std::unexpected(allRes.error());

    std::vector<PeerId> targetPeers(peers.begin(), peers.end());
    std::sort(targetPeers.begin(), targetPeers.end());

    for (const auto& conv : *allRes) {
        std::vector<PeerId> convPeers = conv.participants;
        std::sort(convPeers.begin(), convPeers.end());
        if (convPeers == targetPeers) {
            return conv;
        }
    }
    return std::unexpected(Error::make(ErrorCode::NotFound, "No conversation found with matching participants"));
}

Result<std::vector<Conversation>> SqliteConversationRepository::listAll() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT conversation_id, participants, created_at, last_message_id "
        "FROM conversations ORDER BY created_at DESC;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    std::vector<Conversation> list;
    auto& stmt = *stmtRes;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;
        list.push_back(parseConversationRow(stmt.get()));
    }

    pool_->release(std::move(conn));
    return list;
}

}  // namespace p2p
