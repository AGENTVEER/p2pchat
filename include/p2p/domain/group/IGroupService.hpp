#pragma once

// include/p2p/domain/group/IGroupService.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"

#include <span>
#include <string>

namespace p2p {

class IGroupService {
public:
    virtual ~IGroupService() noexcept = default;

    [[nodiscard]] virtual Result<GroupId>   createGroup(std::string name, std::span<const PeerId> members) = 0;
    [[nodiscard]] virtual Result<MessageId> sendMessage(const GroupId& groupId, std::string text) = 0;
    [[nodiscard]] virtual Result<void>      addMember(const GroupId& groupId, const PeerId& peerId) = 0;
    [[nodiscard]] virtual Result<void>      removeMember(const GroupId& groupId, const PeerId& peerId) = 0;
};

}  // namespace p2p
