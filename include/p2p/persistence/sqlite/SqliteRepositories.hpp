#pragma once

#include "p2p/persistence/repositories/Repositories.hpp"
#include "p2p/persistence/database/DatabaseConnectionPool.hpp"
#include <cstring>
#include <sstream>

namespace p2p::persistence {

// 1. SqliteIdentityRepository
class SqliteIdentityRepository : public IIdentityRepository {
public:
    explicit SqliteIdentityRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::KeyPair& keys) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO identities (peer_id, public_key, private_key) VALUES (?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare identity insert");
        }

        sqlite3_bind_blob(stmt, 1, keys.identity.peerId.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, keys.identity.publicKey.rawData(), 32, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 3, keys.privateKey.data(), 32, SQLITE_STATIC);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to execute identity save");
        }
        return common::Result<void>::ok();
    }

    common::Result<domain::KeyPair> load() override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT peer_id, public_key, private_key FROM identities LIMIT 1;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare identity select");
        }

        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "No identity found");
        }

        domain::NodeIdentity ident;
        std::memcpy(ident.peerId.rawData(), sqlite3_column_blob(stmt, 0), 20);
        std::memcpy(ident.publicKey.rawData(), sqlite3_column_blob(stmt, 1), 32);

        const uint8_t* privBytes = static_cast<const uint8_t*>(sqlite3_column_blob(stmt, 2));
        std::span<const uint8_t, 32> privSpan(privBytes, 32);
        domain::KeyPair kp(ident, privSpan);

        sqlite3_finalize(stmt);
        return kp;
    }

    bool exists() override {
        return load().isOk();
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 2. SqliteProfileRepository
class SqliteProfileRepository : public IProfileRepository {
public:
    explicit SqliteProfileRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::IdentityProfile& profile) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO profile (id, alias) VALUES (1, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare profile insert");
        }

        sqlite3_bind_text(stmt, 1, profile.alias.c_str(), -1, SQLITE_STATIC);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to execute profile save");
        }
        return common::Result<void>::ok();
    }

    common::Result<domain::IdentityProfile> load() override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT alias FROM profile WHERE id = 1;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare profile select");
        }

        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "No profile found");
        }

        domain::IdentityProfile profile;
        const char* aliasText = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        if (aliasText) profile.alias = aliasText;

        sqlite3_finalize(stmt);
        return profile;
    }

    bool exists() override {
        return load().isOk();
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 3. SqlitePeerRepository
class SqlitePeerRepository : public IPeerRepository {
public:
    explicit SqlitePeerRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::PeerRecord& rec) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO peers (peer_id, public_key, alias, endpoints, last_seen, fail_count) VALUES (?, ?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare peer insert");
        }

        sqlite3_bind_blob(stmt, 1, rec.peerId.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, rec.publicKey.rawData(), 32, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, rec.alias.c_str(), -1, SQLITE_STATIC);
        
        // Simple serialization of endpoints: ip:port:transport,
        std::string epStr;
        for (const auto& ep : rec.endpoints) {
            epStr += std::format("{}:{}:{};", ep.address, ep.port, static_cast<int>(ep.transport));
        }
        sqlite3_bind_text(stmt, 4, epStr.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int64(stmt, 5, rec.lastSeen.epochMs);
        sqlite3_bind_int(stmt, 6, static_cast<int>(rec.failCount));

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) return common::Error(common::ErrorCode::DatabaseError, "Failed to save peer");
        return common::Result<void>::ok();
    }

    common::Result<domain::PeerRecord> getById(const common::PeerId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT peer_id, public_key, alias, endpoints, last_seen, fail_count FROM peers WHERE peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare peer select");
        }

        sqlite3_bind_blob(stmt, 1, id.rawData(), 20, SQLITE_STATIC);
        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "Peer not found");
        }

        domain::PeerRecord rec;
        std::memcpy(rec.peerId.rawData(), sqlite3_column_blob(stmt, 0), 20);
        std::memcpy(rec.publicKey.rawData(), sqlite3_column_blob(stmt, 1), 32);
        
        const char* aliasText = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        if (aliasText) rec.alias = aliasText;

        const char* epText = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        if (epText) {
            std::string eps(epText);
            std::stringstream ss(eps);
            std::string item;
            while (std::getline(ss, item, ';')) {
                if (item.empty()) continue;
                size_t c1 = item.find(':');
                size_t c2 = item.find(':', c1 + 1);
                if (c1 != std::string::npos && c2 != std::string::npos) {
                    domain::PeerEndpoint ep;
                    ep.address = item.substr(0, c1);
                    ep.port = static_cast<uint16_t>(std::stoi(item.substr(c1 + 1, c2 - c1 - 1)));
                    ep.transport = static_cast<common::Transport>(std::stoi(item.substr(c2 + 1)));
                    rec.endpoints.push_back(ep);
                }
            }
        }

        rec.lastSeen = common::Timestamp(sqlite3_column_int64(stmt, 4));
        rec.failCount = static_cast<uint32_t>(sqlite3_column_int(stmt, 5));

        sqlite3_finalize(stmt);
        return rec;
    }

    common::Result<std::vector<domain::PeerRecord>> listAll() override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT peer_id FROM peers;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare list peers");
        }

        std::vector<domain::PeerRecord> peers;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            common::PeerId id;
            std::memcpy(id.rawData(), sqlite3_column_blob(stmt, 0), 20);
            auto peerRes = getById(id);
            if (peerRes.isOk()) peers.push_back(peerRes.value());
        }

        sqlite3_finalize(stmt);
        return peers;
    }

    common::Result<void> deleteById(const common::PeerId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "DELETE FROM peers WHERE peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare delete peer");
        }
        sqlite3_bind_blob(stmt, 1, id.rawData(), 20, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<void> incrementFailCount(const common::PeerId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "UPDATE peers SET fail_count = fail_count + 1 WHERE peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, id.rawData(), 20, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<void> resetFailCount(const common::PeerId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "UPDATE peers SET fail_count = 0 WHERE peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, id.rawData(), 20, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<int> deleteStale(int64_t olderThanMs) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "DELETE FROM peers WHERE last_seen < ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, olderThanMs);
        sqlite3_step(stmt);
        int deleted = sqlite3_changes(connRes->handle());
        sqlite3_finalize(stmt);
        return deleted;
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 4. SqliteMessageRepository (with message_delivery_states)
class SqliteMessageRepository : public IMessageRepository {
public:
    explicit SqliteMessageRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::Message& msg) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO messages (message_id, conversation_id, sender_id, content_text, timestamp) VALUES (?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare message insert");
        }

        sqlite3_bind_blob(stmt, 1, msg.messageId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, msg.conversationId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 3, msg.sender.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 4, msg.content.text.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int64(stmt, 5, msg.timestamp.epochMs);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) return common::Error(common::ErrorCode::DatabaseError, "Failed to save message");
        return common::Result<void>::ok();
    }

    common::Result<domain::Message> getById(const common::MessageId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT message_id, conversation_id, sender_id, content_text, timestamp FROM messages WHERE message_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare message select");
        }

        sqlite3_bind_blob(stmt, 1, id.rawData(), 16, SQLITE_STATIC);
        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "Message not found");
        }

        domain::Message msg;
        std::memcpy(msg.messageId.rawData(), sqlite3_column_blob(stmt, 0), 16);
        std::memcpy(msg.conversationId.rawData(), sqlite3_column_blob(stmt, 1), 16);
        std::memcpy(msg.sender.rawData(), sqlite3_column_blob(stmt, 2), 20);
        msg.content.text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        msg.timestamp = common::Timestamp(sqlite3_column_int64(stmt, 4));

        sqlite3_finalize(stmt);
        return msg;
    }

    common::Result<std::vector<domain::Message>> listByConversation(
        const common::ConversationId& convId, int limit, int offset) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT message_id, conversation_id, sender_id, content_text, timestamp FROM messages WHERE conversation_id = ? ORDER BY timestamp DESC LIMIT ? OFFSET ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare list messages");
        }

        sqlite3_bind_blob(stmt, 1, convId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 2, limit);
        sqlite3_bind_int(stmt, 3, offset);

        std::vector<domain::Message> msgs;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            domain::Message msg;
            std::memcpy(msg.messageId.rawData(), sqlite3_column_blob(stmt, 0), 16);
            std::memcpy(msg.conversationId.rawData(), sqlite3_column_blob(stmt, 1), 16);
            std::memcpy(msg.sender.rawData(), sqlite3_column_blob(stmt, 2), 20);
            msg.content.text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
            msg.timestamp = common::Timestamp(sqlite3_column_int64(stmt, 4));
            msgs.push_back(msg);
        }

        sqlite3_finalize(stmt);
        return msgs;
    }

    common::Result<void> updateStatus(
        const common::MessageId& msgId, const common::PeerId& peerId, common::DeliveryState status) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO message_delivery_states (message_id, peer_id, delivery_state, updated_at) VALUES (?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr) != SQLITE_OK) {
            return common::Error(common::ErrorCode::DatabaseError, "Failed to prepare update delivery state");
        }

        sqlite3_bind_blob(stmt, 1, msgId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, peerId.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 3, static_cast<int>(status));
        sqlite3_bind_int64(stmt, 4, common::Timestamp::now().epochMs);

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<int> deleteExpired(int64_t beforeMs) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "DELETE FROM messages WHERE timestamp < ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, beforeMs);
        sqlite3_step(stmt);
        int deleted = sqlite3_changes(connRes->handle());
        sqlite3_finalize(stmt);
        return deleted;
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 5. SqliteConversationRepository
class SqliteConversationRepository : public IConversationRepository {
public:
    explicit SqliteConversationRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::Conversation& conv) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO conversations (conversation_id, participants, created_at, last_message_id) VALUES (?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, conv.conversationId.rawData(), 16, SQLITE_STATIC);
        
        std::string parts;
        for (const auto& p : conv.participants) {
            parts += p.toHex() + ";";
        }
        sqlite3_bind_text(stmt, 2, parts.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int64(stmt, 3, conv.createdAt.epochMs);
        sqlite3_bind_blob(stmt, 4, conv.lastMessageId.rawData(), 16, SQLITE_STATIC);

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<domain::Conversation> getById(const common::ConversationId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT conversation_id, participants, created_at, last_message_id FROM conversations WHERE conversation_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, id.rawData(), 16, SQLITE_STATIC);

        if (sqlite3_step(stmt) != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "Conversation not found");
        }

        domain::Conversation conv;
        std::memcpy(conv.conversationId.rawData(), sqlite3_column_blob(stmt, 0), 16);
        
        const char* pText = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        if (pText) {
            std::string parts(pText);
            std::stringstream ss(parts);
            std::string hex;
            while (std::getline(ss, hex, ';')) {
                if (!hex.empty()) conv.participants.push_back(common::PeerId::fromHex(hex));
            }
        }
        conv.createdAt = common::Timestamp(sqlite3_column_int64(stmt, 2));
        if (sqlite3_column_blob(stmt, 3)) {
            std::memcpy(conv.lastMessageId.rawData(), sqlite3_column_blob(stmt, 3), 16);
        }

        sqlite3_finalize(stmt);
        return conv;
    }

    common::Result<domain::Conversation> findByParticipants(const std::vector<common::PeerId>& peers) override {
        auto listRes = listAll();
        if (!listRes.isOk()) return listRes.error();

        for (const auto& conv : listRes.value()) {
            if (conv.participants.size() == peers.size()) {
                bool match = true;
                for (const auto& p : peers) {
                    if (std::find(conv.participants.begin(), conv.participants.end(), p) == conv.participants.end()) {
                        match = false;
                        break;
                    }
                }
                if (match) return conv;
            }
        }
        return common::Error(common::ErrorCode::NotFound, "Conversation not found for participants");
    }

    common::Result<std::vector<domain::Conversation>> listAll() override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT conversation_id FROM conversations;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        std::vector<domain::Conversation> list;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            common::ConversationId id;
            std::memcpy(id.rawData(), sqlite3_column_blob(stmt, 0), 16);
            auto convRes = getById(id);
            if (convRes.isOk()) list.push_back(convRes.value());
        }

        sqlite3_finalize(stmt);
        return list;
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 6. SqliteGroupRepository
class SqliteGroupRepository : public IGroupRepository {
public:
    explicit SqliteGroupRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::Group& grp) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO groups (group_id, name, owner_id, key_version) VALUES (?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, grp.groupId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, grp.name.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 3, grp.owner.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 4, grp.keyVersion);

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<domain::Group> getById(const common::GroupId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT group_id, name, owner_id, key_version FROM groups WHERE group_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, id.rawData(), 16, SQLITE_STATIC);

        if (sqlite3_step(stmt) != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "Group not found");
        }

        domain::Group grp;
        std::memcpy(grp.groupId.rawData(), sqlite3_column_blob(stmt, 0), 16);
        grp.name = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        std::memcpy(grp.owner.rawData(), sqlite3_column_blob(stmt, 2), 20);
        grp.keyVersion = sqlite3_column_int(stmt, 3);

        sqlite3_finalize(stmt);
        return grp;
    }

    common::Result<void> addMember(const common::GroupId& groupId, const domain::GroupMember& member) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO group_members (group_id, peer_id, role, joined_at) VALUES (?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, groupId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, member.peerId.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 3, static_cast<int>(member.role));
        sqlite3_bind_int64(stmt, 4, member.joinedAt.epochMs);

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<void> removeMember(const common::GroupId& groupId, const common::PeerId& peerId) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "DELETE FROM group_members WHERE group_id = ? AND peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, groupId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, peerId.rawData(), 20, SQLITE_STATIC);

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<std::vector<domain::GroupMember>> listMembers(const common::GroupId& groupId) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT peer_id, role, joined_at FROM group_members WHERE group_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, groupId.rawData(), 16, SQLITE_STATIC);

        std::vector<domain::GroupMember> members;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            domain::GroupMember m;
            std::memcpy(m.peerId.rawData(), sqlite3_column_blob(stmt, 0), 20);
            m.role = static_cast<common::GroupRole>(sqlite3_column_int(stmt, 1));
            m.joinedAt = common::Timestamp(sqlite3_column_int64(stmt, 2));
            members.push_back(m);
        }

        sqlite3_finalize(stmt);
        return members;
    }

    common::Result<void> updateKeyVersion(const common::GroupId& groupId, int version) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "UPDATE groups SET key_version = ? WHERE group_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, version);
        sqlite3_bind_blob(stmt, 2, groupId.rawData(), 16, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 7. SqliteGroupKeyRepository
class SqliteGroupKeyRepository : public IGroupKeyRepository {
public:
    explicit SqliteGroupKeyRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::GroupKey& key) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO group_keys (group_id, version, key_bytes, created_at) VALUES (?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, key.groupId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 2, key.version);
        sqlite3_bind_blob(stmt, 3, key.keyBytes.data(), 32, SQLITE_STATIC);
        sqlite3_bind_int64(stmt, 4, key.createdAt.epochMs);

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<domain::GroupKey> getLatest(const common::GroupId& groupId) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT group_id, version, key_bytes, created_at FROM group_keys WHERE group_id = ? ORDER BY version DESC LIMIT 1;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, groupId.rawData(), 16, SQLITE_STATIC);

        if (sqlite3_step(stmt) != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "Group key not found");
        }

        domain::GroupKey key;
        std::memcpy(key.groupId.rawData(), sqlite3_column_blob(stmt, 0), 16);
        key.version = sqlite3_column_int(stmt, 1);
        std::memcpy(key.keyBytes.data(), sqlite3_column_blob(stmt, 2), 32);
        key.createdAt = common::Timestamp(sqlite3_column_int64(stmt, 3));

        sqlite3_finalize(stmt);
        return key;
    }

    common::Result<std::vector<domain::GroupKey>> listVersions(const common::GroupId& groupId) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT group_id, version, key_bytes, created_at FROM group_keys WHERE group_id = ? ORDER BY version ASC;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, groupId.rawData(), 16, SQLITE_STATIC);

        std::vector<domain::GroupKey> keys;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            domain::GroupKey key;
            std::memcpy(key.groupId.rawData(), sqlite3_column_blob(stmt, 0), 16);
            key.version = sqlite3_column_int(stmt, 1);
            std::memcpy(key.keyBytes.data(), sqlite3_column_blob(stmt, 2), 32);
            key.createdAt = common::Timestamp(sqlite3_column_int64(stmt, 3));
            keys.push_back(key);
        }

        sqlite3_finalize(stmt);
        return keys;
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 8. SqliteFileTransferRepository
class SqliteFileTransferRepository : public IFileTransferRepository {
public:
    explicit SqliteFileTransferRepository(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> save(const domain::FileTransfer& rec) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT OR REPLACE INTO file_transfers (transfer_id, peer_id, file_name, file_size, total_chunks, chunk_bitfield, sha256, direction, status) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, rec.transferId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, rec.peerId.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, rec.fileName.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int64(stmt, 4, static_cast<int64_t>(rec.fileSize));
        sqlite3_bind_int(stmt, 5, static_cast<int>(rec.totalChunks));
        
        auto bfBytes = rec.chunkBitfield.serialize();
        sqlite3_bind_blob(stmt, 6, bfBytes.data(), static_cast<int>(bfBytes.size()), SQLITE_STATIC);
        sqlite3_bind_text(stmt, 7, rec.sha256.c_str(), -1, SQLITE_STATIC);
        sqlite3_bind_int(stmt, 8, static_cast<int>(rec.direction));
        sqlite3_bind_int(stmt, 9, static_cast<int>(rec.status()));

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<domain::FileTransfer> getById(const common::TransferId& id) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT transfer_id, peer_id, file_name, file_size, total_chunks, chunk_bitfield, sha256, direction, status FROM file_transfers WHERE transfer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, id.rawData(), 16, SQLITE_STATIC);

        if (sqlite3_step(stmt) != SQLITE_ROW) {
            sqlite3_finalize(stmt);
            return common::Error(common::ErrorCode::NotFound, "File transfer not found");
        }

        common::TransferId tid;
        std::memcpy(tid.rawData(), sqlite3_column_blob(stmt, 0), 16);
        common::PeerId pid;
        std::memcpy(pid.rawData(), sqlite3_column_blob(stmt, 1), 20);
        std::string fileName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        uint64_t fileSize = static_cast<uint64_t>(sqlite3_column_int64(stmt, 3));
        uint32_t totalChunks = static_cast<uint32_t>(sqlite3_column_int(stmt, 4));

        const uint8_t* bfBlob = static_cast<const uint8_t*>(sqlite3_column_blob(stmt, 5));
        int bfSize = sqlite3_column_bytes(stmt, 5);
        common::ChunkBitfield bf;
        if (bfBlob && bfSize > 0) {
            bf.deserialize({bfBlob, static_cast<size_t>(bfSize)}, totalChunks);
        }

        std::string sha256 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        common::TransferDirection dir = static_cast<common::TransferDirection>(sqlite3_column_int(stmt, 7));

        domain::FileTransfer transfer(tid, pid, fileName, fileSize, totalChunks, sha256, dir);
        transfer.chunkBitfield = bf;

        sqlite3_finalize(stmt);
        return transfer;
    }

    common::Result<void> updateBitfield(const common::TransferId& id, const common::ChunkBitfield& bitfield) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "UPDATE file_transfers SET chunk_bitfield = ? WHERE transfer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        auto bytes = bitfield.serialize();
        sqlite3_bind_blob(stmt, 1, bytes.data(), static_cast<int>(bytes.size()), SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, id.rawData(), 16, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<void> updateStatus(const common::TransferId& id, common::TransferStatus status) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "UPDATE file_transfers SET status = ? WHERE transfer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_int(stmt, 1, static_cast<int>(status));
        sqlite3_bind_blob(stmt, 2, id.rawData(), 16, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<std::vector<domain::FileTransfer>> listIncomplete() override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT transfer_id FROM file_transfers WHERE status IN (0, 1, 2, 3);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        std::vector<domain::FileTransfer> list;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            common::TransferId id;
            std::memcpy(id.rawData(), sqlite3_column_blob(stmt, 0), 16);
            auto tRes = getById(id);
            if (tRes.isOk()) list.push_back(tRes.value());
        }

        sqlite3_finalize(stmt);
        return list;
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

// 9. SqliteOfflineMessageStore
class SqliteOfflineMessageStore : public IOfflineMessageStore {
public:
    explicit SqliteOfflineMessageStore(std::shared_ptr<DatabaseConnectionPool> pool) : pool_(std::move(pool)) {}

    common::Result<void> store(const domain::MessageEnvelope& envelope, const common::PeerId& targetPeer) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "INSERT INTO offline_messages (peer_id, message_id, payload, stored_at, expires_at) VALUES (?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);

        sqlite3_bind_blob(stmt, 1, targetPeer.rawData(), 20, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 2, envelope.messageId.rawData(), 16, SQLITE_STATIC);
        sqlite3_bind_blob(stmt, 3, envelope.payload.data(), static_cast<int>(envelope.payload.size()), SQLITE_STATIC);
        sqlite3_bind_int64(stmt, 4, envelope.timestamp.epochMs);
        sqlite3_bind_int64(stmt, 5, envelope.timestamp.epochMs + 7 * 24 * 3600 * 1000LL); // 7 days expiry

        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<std::vector<domain::MessageEnvelope>> retrieve(const common::PeerId& peerId) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "SELECT message_id, payload, stored_at FROM offline_messages WHERE peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, peerId.rawData(), 20, SQLITE_STATIC);

        std::vector<domain::MessageEnvelope> envelopes;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            domain::MessageEnvelope env;
            std::memcpy(env.messageId.rawData(), sqlite3_column_blob(stmt, 0), 16);
            
            const uint8_t* pBlob = static_cast<const uint8_t*>(sqlite3_column_blob(stmt, 1));
            int pSize = sqlite3_column_bytes(stmt, 1);
            if (pBlob && pSize > 0) env.payload.assign(pBlob, pBlob + pSize);

            env.timestamp = common::Timestamp(sqlite3_column_int64(stmt, 2));
            envelopes.push_back(env);
        }

        sqlite3_finalize(stmt);
        return envelopes;
    }

    common::Result<void> deleteForPeer(const common::PeerId& peerId) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "DELETE FROM offline_messages WHERE peer_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_blob(stmt, 1, peerId.rawData(), 20, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return common::Result<void>::ok();
    }

    common::Result<int> deleteExpired(int64_t nowMs) override {
        auto connRes = pool_->acquire();
        if (!connRes.isOk()) return connRes.error();

        const char* sql = "DELETE FROM offline_messages WHERE expires_at < ?;";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(connRes->handle(), sql, -1, &stmt, nullptr);
        sqlite3_bind_int64(stmt, 1, nowMs);
        sqlite3_step(stmt);
        int deleted = sqlite3_changes(connRes->handle());
        sqlite3_finalize(stmt);
        return deleted;
    }

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

} // namespace p2p::persistence
