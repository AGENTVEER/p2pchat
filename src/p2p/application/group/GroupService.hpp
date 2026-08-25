#pragma once

// src/p2p/application/group/GroupService.hpp

#include "p2p/application/events/EventBus.hpp"
#include "p2p/application/group/GroupKeyManager.hpp"
#include "p2p/domain/delivery/IDeliveryManager.hpp"
#include "p2p/domain/group/IGroupService.hpp"
#include "p2p/domain/messaging/IMessagingService.hpp"
#include "p2p/ports/persistence/IGroupRepository.hpp"

#include <memory>

namespace p2p {

class GroupService : public IGroupService {
public:
    GroupService(
        PeerId                              selfId,
        std::shared_ptr<IGroupRepository>   groupRepo,
        std::shared_ptr<GroupKeyManager>    keyManager,
        std::shared_ptr<IDeliveryManager>   deliveryManager,
        std::shared_ptr<IMessagingService>  messagingService,
        std::shared_ptr<EventBus>           eventBus) noexcept;

    [[nodiscard]] Result<GroupId>   createGroup(std::string name, std::span<const PeerId> members) override;
    [[nodiscard]] Result<MessageId> sendMessage(const GroupId& groupId, std::string text) override;
    [[nodiscard]] Result<void>      addMember(const GroupId& groupId, const PeerId& peerId) override;
    [[nodiscard]] Result<void>      removeMember(const GroupId& groupId, const PeerId& peerId) override;

    [[nodiscard]] std::shared_ptr<GroupKeyManager> keyManager() const noexcept { return keyManager_; }

private:
    PeerId                              selfId_;
    std::shared_ptr<IGroupRepository>   groupRepo_;
    std::shared_ptr<GroupKeyManager>    keyManager_;
    std::shared_ptr<IDeliveryManager>   deliveryManager_;
    std::shared_ptr<IMessagingService>  messagingService_;
    std::shared_ptr<EventBus>           eventBus_;
};

}  // namespace p2p
