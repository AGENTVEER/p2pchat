#pragma once

// src/p2p/application/dht/DHTStorage.hpp

#include "p2p/application/dht/StorageQuotaManager.hpp"
#include "p2p/common/Result.hpp"
#include "p2p/domain/dht/DHTRecord.hpp"
#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"

#include <memory>
#include <mutex>
#include <vector>

namespace p2p {

class DHTStorage {
public:
    explicit DHTStorage(
        std::shared_ptr<DatabaseConnectionPool> pool,
        std::shared_ptr<StorageQuotaManager>    quotaManager = nullptr) noexcept;

    [[nodiscard]] Result<void>      put(const DHTRecord& record, const PeerId& publisherId);
    [[nodiscard]] Result<DHTRecord> get(const PeerId& key);
    [[nodiscard]] Result<void>      remove(const PeerId& key);
    [[nodiscard]] Result<int>       cleanExpired();

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
    std::shared_ptr<StorageQuotaManager>    quotaManager_;
};

}  // namespace p2p
