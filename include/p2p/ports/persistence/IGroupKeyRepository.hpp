#pragma once

// include/p2p/ports/persistence/IGroupKeyRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/domain/group/GroupKey.hpp"

#include <vector>

namespace p2p {

class IGroupKeyRepository {
public:
    virtual ~IGroupKeyRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>                  save(const GroupKey& key) = 0;
    [[nodiscard]] virtual Result<GroupKey>              getLatest(const GroupId& groupId) = 0;
    [[nodiscard]] virtual Result<GroupKey>              getByVersion(const GroupId& groupId, int version) = 0;
    [[nodiscard]] virtual Result<std::vector<GroupKey>> listVersions(const GroupId& groupId) = 0;
};

}  // namespace p2p
