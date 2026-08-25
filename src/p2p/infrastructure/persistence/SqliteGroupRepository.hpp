#pragma once

// src/p2p/infrastructure/persistence/SqliteGroupRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IGroupRepository.hpp"

#include <memory>

namespace p2p {

class SqliteGroupRepository : public IGroupRepository {
public:
    explicit SqliteGroupRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                     save(const Group& grp) override;
    [[nodiscard]] Result<Group>                    getById(const GroupId& id) override;
    [[nodiscard]] Result<void>                     addMember(const GroupId& groupId, const GroupMember& member) override;
    [[nodiscard]] Result<void>                     removeMember(const GroupId& groupId, const PeerId& peerId) override;
    [[nodiscard]] Result<std::vector<GroupMember>> listMembers(const GroupId& groupId) override;
    [[nodiscard]] Result<void>                     updateKeyVersion(const GroupId& groupId, int version) override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
