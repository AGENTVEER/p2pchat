#pragma once

// src/p2p/infrastructure/persistence/SqlitePeerRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IPeerRepository.hpp"

#include <memory>

namespace p2p {

class SqlitePeerRepository : public IPeerRepository {
public:
    explicit SqlitePeerRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                   save(const PeerRecord& rec) override;
    [[nodiscard]] Result<PeerRecord>             getById(const PeerId& id) override;
    [[nodiscard]] Result<std::vector<PeerRecord>> listAll() override;
    [[nodiscard]] Result<void>                   deleteById(const PeerId& id) override;
    [[nodiscard]] Result<void>                   incrementFailCount(const PeerId& id) override;
    [[nodiscard]] Result<void>                   resetFailCount(const PeerId& id) override;
    [[nodiscard]] Result<int>                    deleteStale(std::int64_t olderThanMs) override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
