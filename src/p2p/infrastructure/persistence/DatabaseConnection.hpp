#pragma once

// src/p2p/infrastructure/persistence/DatabaseConnection.hpp

#include "p2p/common/Result.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace p2p {

/// RAII statement wrapper.
class Statement {
public:
    explicit Statement(sqlite3_stmt* stmt) noexcept : stmt_{stmt} {}
    ~Statement() noexcept;

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    Statement(Statement&& other) noexcept;
    Statement& operator=(Statement&& other) noexcept;

    [[nodiscard]] sqlite3_stmt* get() const noexcept { return stmt_; }

    Result<void> bindBlob(int index, const void* data, std::size_t size);
    Result<void> bindText(int index, const std::string& text);
    Result<void> bindInt64(int index, std::int64_t val);
    Result<void> bindInt(int index, int val);
    Result<void> bindNull(int index);

    [[nodiscard]] Result<bool> step(); // true if SQLITE_ROW, false if SQLITE_DONE
    void reset();

private:
    sqlite3_stmt* stmt_{nullptr};
};

/// RAII SQLite Database Connection.
class DatabaseConnection {
public:
    explicit DatabaseConnection(sqlite3* db) noexcept : db_{db} {}
    ~DatabaseConnection() noexcept;

    DatabaseConnection(const DatabaseConnection&) = delete;
    DatabaseConnection& operator=(const DatabaseConnection&) = delete;
    DatabaseConnection(DatabaseConnection&& other) noexcept;
    DatabaseConnection& operator=(DatabaseConnection&& other) noexcept;

    [[nodiscard]] sqlite3* get() const noexcept { return db_; }

    [[nodiscard]] Result<void>      execute(const std::string& sql);
    [[nodiscard]] Result<Statement> prepare(const std::string& sql);

    [[nodiscard]] Result<void> beginTransaction();
    [[nodiscard]] Result<void> commit();
    [[nodiscard]] Result<void> rollback();

    void close() noexcept;

private:
    sqlite3* db_{nullptr};
};

}  // namespace p2p
