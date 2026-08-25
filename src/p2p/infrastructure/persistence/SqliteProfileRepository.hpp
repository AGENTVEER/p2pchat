#pragma once

// src/p2p/infrastructure/persistence/SqliteProfileRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IProfileRepository.hpp"

#include <memory>

namespace p2p {

class SqliteProfileRepository : public IProfileRepository {
public:
    explicit SqliteProfileRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>            save(const IdentityProfile& profile) override;
    [[nodiscard]] Result<IdentityProfile> load() override;
    [[nodiscard]] bool                    exists() override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
