// src/p2p/infrastructure/persistence/DatabaseConnection.cpp

#include "p2p/infrastructure/persistence/DatabaseConnection.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

// ── Statement ────────────────────────────────────────────────────────────────

Statement::~Statement() noexcept {
    if (stmt_) {
        sqlite3_finalize(stmt_);
        stmt_ = nullptr;
    }
}

Statement::Statement(Statement&& other) noexcept : stmt_{other.stmt_} {
    other.stmt_ = nullptr;
}

Statement& Statement::operator=(Statement&& other) noexcept {
    if (this != &other) {
        if (stmt_) sqlite3_finalize(stmt_);
        stmt_ = other.stmt_;
        other.stmt_ = nullptr;
    }
    return *this;
}

Result<void> Statement::bindBlob(int index, const void* data, std::size_t size) {
    if (sqlite3_bind_blob(stmt_, index, data, static_cast<int>(size), SQLITE_TRANSIENT) != SQLITE_OK) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "Failed to bind blob"));
    }
    return {};
}

Result<void> Statement::bindText(int index, const std::string& text) {
    if (sqlite3_bind_text(stmt_, index, text.c_str(), static_cast<int>(text.size()), SQLITE_TRANSIENT) != SQLITE_OK) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "Failed to bind text"));
    }
    return {};
}

Result<void> Statement::bindInt64(int index, std::int64_t val) {
    if (sqlite3_bind_int64(stmt_, index, val) != SQLITE_OK) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "Failed to bind int64"));
    }
    return {};
}

Result<void> Statement::bindInt(int index, int val) {
    if (sqlite3_bind_int(stmt_, index, val) != SQLITE_OK) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "Failed to bind int"));
    }
    return {};
}

Result<void> Statement::bindNull(int index) {
    if (sqlite3_bind_null(stmt_, index) != SQLITE_OK) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "Failed to bind null"));
    }
    return {};
}

Result<bool> Statement::step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    return std::unexpected(Error::make(ErrorCode::PersistenceFailure, "SQLite step failed: " + std::to_string(rc)));
}

void Statement::reset() {
    if (stmt_) {
        sqlite3_reset(stmt_);
        sqlite3_clear_bindings(stmt_);
    }
}

// ── DatabaseConnection ───────────────────────────────────────────────────────

DatabaseConnection::~DatabaseConnection() noexcept {
    close();
}

DatabaseConnection::DatabaseConnection(DatabaseConnection&& other) noexcept : db_{other.db_} {
    other.db_ = nullptr;
}

DatabaseConnection& DatabaseConnection::operator=(DatabaseConnection&& other) noexcept {
    if (this != &other) {
        close();
        db_ = other.db_;
        other.db_ = nullptr;
    }
    return *this;
}

void DatabaseConnection::close() noexcept {
    if (db_) {
        sqlite3_close_v2(db_);
        db_ = nullptr;
    }
}

Result<void> DatabaseConnection::execute(const std::string& sql) {
    char* errmsg = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::string err = errmsg ? errmsg : "Unknown sqlite error";
        sqlite3_free(errmsg);
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, err));
    }
    return {};
}

Result<Statement> DatabaseConnection::prepare(const std::string& sql) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), static_cast<int>(sql.size()), &stmt, nullptr) != SQLITE_OK) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, sqlite3_errmsg(db_)));
    }
    return Statement{stmt};
}

Result<void> DatabaseConnection::beginTransaction() {
    return execute("BEGIN IMMEDIATE TRANSACTION;");
}

Result<void> DatabaseConnection::commit() {
    return execute("COMMIT;");
}

Result<void> DatabaseConnection::rollback() {
    return execute("ROLLBACK;");
}

}  // namespace p2p
