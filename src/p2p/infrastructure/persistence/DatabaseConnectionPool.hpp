#pragma once

// src/p2p/infrastructure/persistence/DatabaseConnectionPool.hpp

#include "p2p/common/Result.hpp"
#include "p2p/infrastructure/persistence/DatabaseConnection.hpp"

#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace p2p {

/// Thread-safe database connection pool with automatic schema application and WAL configuration.
class DatabaseConnectionPool {
public:
    DatabaseConnectionPool(std::string dbPath, std::uint32_t poolSize = 5);
    ~DatabaseConnectionPool();

    DatabaseConnectionPool(const DatabaseConnectionPool&) = delete;
    DatabaseConnectionPool& operator=(const DatabaseConnectionPool&) = delete;

    [[nodiscard]] Result<std::unique_ptr<DatabaseConnection>> acquire();
    void                                                     release(std::unique_ptr<DatabaseConnection> conn);

    [[nodiscard]] Result<void> applySchema();
    [[nodiscard]] const std::string& dbPath() const noexcept { return dbPath_; }

private:
    std::string                                     dbPath_;
    std::uint32_t                                   poolSize_;
    std::mutex                                      mutex_;
    std::condition_variable                         cv_;
    std::vector<std::unique_ptr<DatabaseConnection>> available_;
    bool                                            closed_{false};

    [[nodiscard]] Result<std::unique_ptr<DatabaseConnection>> createConnection();
};

}  // namespace p2p
