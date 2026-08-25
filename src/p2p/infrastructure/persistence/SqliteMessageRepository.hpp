#pragma once

// src/p2p/infrastructure/persistence/SqliteMessageRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IMessageRepository.hpp"

#include <memory>

namespace p2p {

class SqliteMessageRepository : public IMessageRepository {
public:
    explicit SqliteMessageRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                 save(const Message& msg) override;
    [[nodiscard]] Result<Message>              getById(const MessageId& id) override;
    [[nodiscard]] Result<std::vector<Message>> listByConversation(
        const ConversationId& convId, int limit, int offset) override;
    [[nodiscard]] Result<void>                 updateStatus(
        const MessageId& msgId, const PeerId& peerId, DeliveryState status) override;
    [[nodiscard]] Result<int>                  deleteExpired(std::int64_t beforeMs) override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
