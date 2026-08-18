#pragma once

#include "p2p/common/result/Result.hpp"
#include "p2p/logging/Logger.hpp"
#include <sqlite3.h>
#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <queue>
#include <condition_variable>

namespace p2p::persistence {

class DatabaseConnection {
public:
    explicit DatabaseConnection(sqlite3* db) : db_(db) {}
    
    ~DatabaseConnection() {
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
    }

    DatabaseConnection(const DatabaseConnection&) = delete;
    DatabaseConnection& operator=(const DatabaseConnection&) = delete;

    DatabaseConnection(DatabaseConnection&& other) noexcept : db_(other.db_) {
        other.db_ = nullptr;
    }

    DatabaseConnection& operator=(DatabaseConnection&& other) noexcept {
        if (this != &other) {
            if (db_) sqlite3_close(db_);
            db_ = other.db_;
            other.db_ = nullptr;
        }
        return *this;
    }

    common::Result<void> execute(std::string_view sql) {
        char* err_msg = nullptr;
        int rc = sqlite3_exec(db_, sql.data(), nullptr, nullptr, &err_msg);
        if (rc != SQLITE_OK) {
            std::string err = err_msg ? err_msg : "Unknown SQLite error";
            sqlite3_free(err_msg);
            return common::Error(common::ErrorCode::DatabaseError, err);
        }
        return common::Result<void>::ok();
    }

    common::Result<void> beginTransaction() {
        return execute("BEGIN TRANSACTION;");
    }

    common::Result<void> commit() {
        return execute("COMMIT;");
    }

    common::Result<void> rollback() {
        return execute("ROLLBACK;");
    }

    [[nodiscard]] sqlite3* handle() const noexcept { return db_; }

private:
    sqlite3* db_{nullptr};
};

class DatabaseConnectionPool : public std::enable_shared_from_this<DatabaseConnectionPool> {
public:
    static std::shared_ptr<DatabaseConnectionPool> create(std::string dbPath, uint32_t poolSize = 4) {
        auto pool = std::shared_ptr<DatabaseConnectionPool>(new DatabaseConnectionPool(std::move(dbPath), poolSize));
        pool->initialize();
        return pool;
    }

    ~DatabaseConnectionPool() {
        std::lock_guard<std::mutex> lock(mutex_);
        while (!connections_.empty()) {
            connections_.pop();
        }
    }

    class ScopedConnection {
    public:
        ScopedConnection(std::shared_ptr<DatabaseConnectionPool> pool, std::unique_ptr<DatabaseConnection> conn)
            : pool_(std::move(pool)), conn_(std::move(conn)) {}

        ~ScopedConnection() {
            if (pool_ && conn_) {
                pool_->release(std::move(conn_));
            }
        }

        ScopedConnection(const ScopedConnection&) = delete;
        ScopedConnection& operator=(const ScopedConnection&) = delete;

        ScopedConnection(ScopedConnection&&) noexcept = default;
        ScopedConnection& operator=(ScopedConnection&&) noexcept = default;

        [[nodiscard]] DatabaseConnection* operator->() noexcept { return conn_.get(); }
        [[nodiscard]] DatabaseConnection& operator*() noexcept { return *conn_; }
        [[nodiscard]] sqlite3* handle() const noexcept { return conn_->handle(); }

    private:
        std::shared_ptr<DatabaseConnectionPool> pool_;
        std::unique_ptr<DatabaseConnection> conn_;
    };

    common::Result<ScopedConnection> acquire() {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this]() { return !connections_.empty() || isClosed_; });

        if (isClosed_) {
            return common::Error(common::ErrorCode::DatabaseError, "DatabaseConnectionPool is closed");
        }

        auto conn = std::move(connections_.front());
        connections_.pop();
        return ScopedConnection(shared_from_this(), std::move(conn));
    }

    void release(std::unique_ptr<DatabaseConnection> conn) {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.push(std::move(conn));
        cv_.notify_one();
    }

    common::Result<void> applySchema() {
        auto connResult = acquire();
        if (!connResult.isOk()) return connResult.error();
        auto& conn = *connResult;

        const char* schema = R"(
            PRAGMA journal_mode = WAL;
            PRAGMA busy_timeout = 5000;
            PRAGMA foreign_keys = ON;
            PRAGMA synchronous = NORMAL;

            CREATE TABLE IF NOT EXISTS identities (
                peer_id     BLOB PRIMARY KEY,
                public_key  BLOB NOT NULL,
                private_key BLOB NOT NULL
            );

            CREATE TABLE IF NOT EXISTS profile (
                id    INTEGER PRIMARY KEY CHECK (id = 1),
                alias TEXT NOT NULL
            );

            CREATE TABLE IF NOT EXISTS peers (
                peer_id    BLOB PRIMARY KEY,
                public_key BLOB NOT NULL,
                alias      TEXT,
                endpoints  TEXT,
                last_seen  INTEGER NOT NULL,
                fail_count INTEGER DEFAULT 0
            );

            CREATE INDEX IF NOT EXISTS idx_peers_last_seen ON peers(last_seen);
            CREATE INDEX IF NOT EXISTS idx_peers_fail_count ON peers(fail_count);

            CREATE TABLE IF NOT EXISTS conversations (
                conversation_id BLOB PRIMARY KEY,
                participants    TEXT NOT NULL,
                created_at      INTEGER NOT NULL,
                last_message_id BLOB
            );

            CREATE TABLE IF NOT EXISTS messages (
                message_id      BLOB PRIMARY KEY,
                conversation_id BLOB NOT NULL,
                sender_id       BLOB NOT NULL,
                content_text    TEXT NOT NULL,
                timestamp       INTEGER NOT NULL,
                FOREIGN KEY (conversation_id) REFERENCES conversations(conversation_id) ON DELETE CASCADE
            );

            CREATE INDEX IF NOT EXISTS idx_messages_conversation ON messages(conversation_id, timestamp DESC);

            CREATE TABLE IF NOT EXISTS message_delivery_states (
                message_id     BLOB NOT NULL,
                peer_id        BLOB NOT NULL,
                delivery_state INTEGER NOT NULL,
                updated_at     INTEGER NOT NULL,
                PRIMARY KEY (message_id, peer_id),
                FOREIGN KEY (message_id) REFERENCES messages(message_id) ON DELETE CASCADE
            );

            CREATE INDEX IF NOT EXISTS idx_delivery_state ON message_delivery_states(delivery_state);

            CREATE TABLE IF NOT EXISTS groups (
                group_id    BLOB PRIMARY KEY,
                name        TEXT NOT NULL,
                owner_id    BLOB NOT NULL,
                key_version INTEGER NOT NULL DEFAULT 1
            );

            CREATE TABLE IF NOT EXISTS group_members (
                group_id  BLOB NOT NULL,
                peer_id   BLOB NOT NULL,
                role      INTEGER NOT NULL,
                joined_at INTEGER NOT NULL,
                PRIMARY KEY (group_id, peer_id),
                FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS group_keys (
                group_id   BLOB NOT NULL,
                version    INTEGER NOT NULL,
                key_bytes  BLOB NOT NULL,
                created_at INTEGER NOT NULL,
                PRIMARY KEY (group_id, version),
                FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS file_transfers (
                transfer_id    BLOB PRIMARY KEY,
                peer_id        BLOB NOT NULL,
                file_name      TEXT NOT NULL,
                file_size      INTEGER NOT NULL,
                total_chunks   INTEGER NOT NULL,
                chunk_bitfield BLOB NOT NULL,
                sha256         TEXT NOT NULL,
                direction      INTEGER NOT NULL,
                status         INTEGER NOT NULL
            );

            CREATE INDEX IF NOT EXISTS idx_transfers_status ON file_transfers(status);
            CREATE INDEX IF NOT EXISTS idx_transfers_peer   ON file_transfers(peer_id);

            CREATE TABLE IF NOT EXISTS offline_messages (
                id         INTEGER PRIMARY KEY AUTOINCREMENT,
                peer_id    BLOB NOT NULL,
                message_id BLOB NOT NULL,
                payload    BLOB NOT NULL,
                stored_at  INTEGER NOT NULL,
                expires_at INTEGER NOT NULL
            );

            CREATE INDEX IF NOT EXISTS idx_offline_peer   ON offline_messages(peer_id);
            CREATE INDEX IF NOT EXISTS idx_offline_expiry ON offline_messages(expires_at);

            CREATE TABLE IF NOT EXISTS dht_records (
                key_id              BLOB PRIMARY KEY,
                payload             BLOB NOT NULL,
                stored_at           INTEGER NOT NULL,
                expires_at          INTEGER NOT NULL,
                publisher_signature BLOB NOT NULL
            );

            CREATE INDEX IF NOT EXISTS idx_dht_expiry ON dht_records(expires_at);

            CREATE TABLE IF NOT EXISTS dht_quota_usage (
                peer_id     BLOB PRIMARY KEY,
                bytes_used  INTEGER NOT NULL DEFAULT 0
            );
        )";

        return conn->execute(schema);
    }

private:
    DatabaseConnectionPool(std::string dbPath, uint32_t poolSize)
        : dbPath_(std::move(dbPath)), poolSize_(poolSize) {}

    void initialize() {
        for (uint32_t i = 0; i < poolSize_; ++i) {
            sqlite3* db = nullptr;
            int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
            int rc = sqlite3_open_v2(dbPath_.c_str(), &db, flags, nullptr);
            if (rc != SQLITE_OK) {
                if (db) sqlite3_close(db);
                throw std::runtime_error("Failed to open SQLite database: " + dbPath_);
            }
            sqlite3_busy_timeout(db, 5000);
            connections_.push(std::make_unique<DatabaseConnection>(db));
        }
    }

    std::string dbPath_;
    uint32_t poolSize_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::queue<std::unique_ptr<DatabaseConnection>> connections_;
    bool isClosed_{false};
};

} // namespace p2p::persistence
