#pragma once

// src/p2p/infrastructure/persistence/SqliteConversationRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IConversationRepository.hpp"

#include <memory>

namespace p2p {

class SqliteConversationRepository : public IConversationRepository {
public:
    explicit SqliteConversationRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                      save(const Conversation& conv) override;
    [[nodiscard]] Result<Conversation>              getById(const ConversationId& id) override;
    [[nodiscard]] Result<Conversation>              findByParticipants(std::span<const PeerId> peers) override;
    [[nodiscard]] Result<std::vector<Conversation>> listAll() override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
