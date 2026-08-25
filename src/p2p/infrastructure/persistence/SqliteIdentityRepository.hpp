#pragma once

// src/p2p/infrastructure/persistence/SqliteIdentityRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IIdentityRepository.hpp"

#include <memory>

namespace p2p {

class SqliteIdentityRepository : public IIdentityRepository {
public:
    explicit SqliteIdentityRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>    save(const KeyPair& keys) override;
    [[nodiscard]] Result<KeyPair> load() override;
    [[nodiscard]] bool            exists() override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
