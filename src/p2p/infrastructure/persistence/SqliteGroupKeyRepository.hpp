#pragma once

// src/p2p/infrastructure/persistence/SqliteGroupKeyRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IGroupKeyRepository.hpp"

#include <memory>

namespace p2p {

class SqliteGroupKeyRepository : public IGroupKeyRepository {
public:
    explicit SqliteGroupKeyRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                  save(const GroupKey& key) override;
    [[nodiscard]] Result<GroupKey>              getLatest(const GroupId& groupId) override;
    [[nodiscard]] Result<GroupKey>              getByVersion(const GroupId& groupId, int version) override;
    [[nodiscard]] Result<std::vector<GroupKey>> listVersions(const GroupId& groupId) override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
