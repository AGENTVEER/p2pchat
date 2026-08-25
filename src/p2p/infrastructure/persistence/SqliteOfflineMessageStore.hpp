#pragma once

// src/p2p/infrastructure/persistence/SqliteOfflineMessageStore.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IOfflineMessageStore.hpp"

#include <memory>

namespace p2p {

class SqliteOfflineMessageStore : public IOfflineMessageStore {
public:
    explicit SqliteOfflineMessageStore(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                         store(const PeerId& target, const MessageEnvelope& envelope) override;
    [[nodiscard]] Result<std::vector<MessageEnvelope>> retrieve(const PeerId& peerId) override;
    [[nodiscard]] Result<void>                         deleteForPeer(const PeerId& peerId) override;
    [[nodiscard]] Result<int>                          deleteExpired(std::int64_t nowMs) override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
