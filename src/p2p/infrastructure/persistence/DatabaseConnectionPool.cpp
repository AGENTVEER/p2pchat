// src/p2p/infrastructure/persistence/DatabaseConnectionPool.cpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

DatabaseConnectionPool::DatabaseConnectionPool(std::string dbPath, std::uint32_t poolSize)
    : dbPath_{std::move(dbPath)}, poolSize_{poolSize} {}

DatabaseConnectionPool::~DatabaseConnectionPool() {
    std::lock_guard lock(mutex_);
    closed_ = true;
    available_.clear();
}

Result<std::unique_ptr<DatabaseConnection>> DatabaseConnectionPool::createConnection() {
    sqlite3* db = nullptr;
    int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
    if (sqlite3_open_v2(dbPath_.c_str(), &db, flags, nullptr) != SQLITE_OK) {
        std::string err = db ? sqlite3_errmsg(db) : "Failed to open sqlite database";
        if (db) sqlite3_close_v2(db);
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, err));
    }

    auto conn = std::make_unique<DatabaseConnection>(db);

    // Apply basic connection pragmas
    (void)conn->execute("PRAGMA journal_mode = WAL;");
    (void)conn->execute("PRAGMA busy_timeout = 5000;");
    (void)conn->execute("PRAGMA foreign_keys = ON;");
    (void)conn->execute("PRAGMA synchronous = NORMAL;");

    return conn;
}

Result<std::unique_ptr<DatabaseConnection>> DatabaseConnectionPool::acquire() {
    std::unique_lock lock(mutex_);
    if (closed_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Database connection pool is closed"));
    }

    if (!available_.empty()) {
        auto conn = std::move(available_.back());
        available_.pop_back();
        return conn;
    }

    // Allocate a new connection on-demand
    return createConnection();
}

void DatabaseConnectionPool::release(std::unique_ptr<DatabaseConnection> conn) {
    if (!conn) return;
    std::lock_guard lock(mutex_);
    if (closed_ || available_.size() >= poolSize_) {
        conn->close();
    } else {
        available_.push_back(std::move(conn));
        cv_.notify_one();
    }
}

Result<void> DatabaseConnectionPool::applySchema() {
    auto connRes = acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    // Apply migrations inline
    const std::string schemaSql = R"(
        CREATE TABLE IF NOT EXISTS identities (
            peer_id BLOB PRIMARY KEY,
            public_key BLOB NOT NULL,
            private_key BLOB NOT NULL
        );
        CREATE TABLE IF NOT EXISTS profile (
            id INTEGER PRIMARY KEY CHECK (id = 1),
            alias TEXT NOT NULL
        );
        CREATE TABLE IF NOT EXISTS peers (
            peer_id BLOB PRIMARY KEY,
            public_key BLOB NOT NULL,
            alias TEXT,
            endpoints TEXT,
            last_seen INTEGER NOT NULL,
            fail_count INTEGER DEFAULT 0
        );
        CREATE TABLE IF NOT EXISTS conversations (
            conversation_id BLOB PRIMARY KEY,
            participants TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            last_message_id BLOB
        );
        CREATE TABLE IF NOT EXISTS messages (
            message_id BLOB PRIMARY KEY,
            conversation_id BLOB NOT NULL,
            sender_id BLOB NOT NULL,
            content_text TEXT NOT NULL,
            timestamp INTEGER NOT NULL,
            FOREIGN KEY (conversation_id) REFERENCES conversations(conversation_id)
        );
        CREATE TABLE IF NOT EXISTS message_delivery_states (
            message_id BLOB NOT NULL,
            peer_id BLOB NOT NULL,
            delivery_state INTEGER NOT NULL,
            updated_at INTEGER NOT NULL,
            PRIMARY KEY (message_id, peer_id),
            FOREIGN KEY (message_id) REFERENCES messages(message_id)
        );
        CREATE TABLE IF NOT EXISTS groups (
            group_id BLOB PRIMARY KEY,
            name TEXT NOT NULL,
            owner_id BLOB NOT NULL,
            key_version INTEGER NOT NULL DEFAULT 1
        );
        CREATE TABLE IF NOT EXISTS group_members (
            group_id BLOB NOT NULL,
            peer_id BLOB NOT NULL,
            role INTEGER NOT NULL,
            joined_at INTEGER NOT NULL,
            PRIMARY KEY (group_id, peer_id),
            FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
        );
        CREATE TABLE IF NOT EXISTS group_keys (
            group_id BLOB NOT NULL,
            version INTEGER NOT NULL,
            key_bytes BLOB NOT NULL,
            created_at INTEGER NOT NULL,
            PRIMARY KEY (group_id, version),
            FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
        );
        CREATE TABLE IF NOT EXISTS file_transfers (
            transfer_id BLOB PRIMARY KEY,
            peer_id BLOB NOT NULL,
            file_name TEXT NOT NULL,
            file_size INTEGER NOT NULL,
            total_chunks INTEGER NOT NULL,
            chunk_bitfield BLOB NOT NULL,
            sha256 TEXT NOT NULL,
            direction INTEGER NOT NULL,
            status INTEGER NOT NULL
        );
        CREATE TABLE IF NOT EXISTS offline_messages (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            peer_id BLOB NOT NULL,
            message_id BLOB NOT NULL,
            payload BLOB NOT NULL,
            stored_at INTEGER NOT NULL,
            expires_at INTEGER NOT NULL
        );
        CREATE TABLE IF NOT EXISTS dht_records (
            key_id BLOB PRIMARY KEY,
            payload BLOB NOT NULL,
            stored_at INTEGER NOT NULL,
            expires_at INTEGER NOT NULL,
            publisher_signature BLOB NOT NULL
        );
        CREATE TABLE IF NOT EXISTS dht_quota_usage (
            peer_id BLOB PRIMARY KEY,
            bytes_used INTEGER NOT NULL DEFAULT 0
        );
        CREATE INDEX IF NOT EXISTS idx_peers_last_seen ON peers(last_seen);
        CREATE INDEX IF NOT EXISTS idx_peers_fail_count ON peers(fail_count);
        CREATE INDEX IF NOT EXISTS idx_messages_conversation ON messages(conversation_id, timestamp DESC);
        CREATE INDEX IF NOT EXISTS idx_delivery_state ON message_delivery_states(delivery_state);
        CREATE INDEX IF NOT EXISTS idx_transfers_status ON file_transfers(status);
        CREATE INDEX IF NOT EXISTS idx_transfers_peer ON file_transfers(peer_id);
        CREATE INDEX IF NOT EXISTS idx_offline_peer ON offline_messages(peer_id);
        CREATE INDEX IF NOT EXISTS idx_offline_expiry ON offline_messages(expires_at);
        CREATE INDEX IF NOT EXISTS idx_dht_expiry ON dht_records(expires_at);
    )";

    auto res = conn->execute(schemaSql);
    release(std::move(conn));
    return res;
}

}  // namespace p2p
