#pragma once

// src/p2p/application/group/GroupKeyManager.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/domain/group/GroupKey.hpp"
#include "p2p/ports/persistence/IGroupKeyRepository.hpp"

#include <memory>
#include <span>
#include <vector>

namespace p2p {

class GroupKeyManager {
public:
    explicit GroupKeyManager(std::shared_ptr<IGroupKeyRepository> keyRepo) noexcept
        : keyRepo_{std::move(keyRepo)} {}

    [[nodiscard]] Result<GroupKey> create(const GroupId& groupId);
    [[nodiscard]] Result<GroupKey> rotate(const GroupId& groupId);
    [[nodiscard]] Result<GroupKey> current(const GroupId& groupId);
    [[nodiscard]] Result<std::vector<std::byte>> encryptPayload(
        const GroupId&             groupId,
        std::span<const std::byte> payload);
    [[nodiscard]] Result<std::vector<std::byte>> decryptPayload(
        const GroupId&             groupId,
        std::span<const std::byte> ciphertext,
        int                        version = -1);

private:
    std::shared_ptr<IGroupKeyRepository> keyRepo_;
};

}  // namespace p2p
