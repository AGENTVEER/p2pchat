#pragma once

// include/p2p/ports/persistence/IGroupRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/group/Group.hpp"
#include "p2p/domain/group/GroupMember.hpp"

#include <vector>

namespace p2p {

class IGroupRepository {
public:
    virtual ~IGroupRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>                     save(const Group& grp) = 0;
    [[nodiscard]] virtual Result<Group>                    getById(const GroupId& id) = 0;
    [[nodiscard]] virtual Result<void>                     addMember(const GroupId& groupId, const GroupMember& member) = 0;
    [[nodiscard]] virtual Result<void>                     removeMember(const GroupId& groupId, const PeerId& peerId) = 0;
    [[nodiscard]] virtual Result<std::vector<GroupMember>> listMembers(const GroupId& groupId) = 0;
    [[nodiscard]] virtual Result<void>                     updateKeyVersion(const GroupId& groupId, int version) = 0;
};

}  // namespace p2p
