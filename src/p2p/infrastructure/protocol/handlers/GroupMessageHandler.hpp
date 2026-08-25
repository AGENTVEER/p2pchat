#pragma once

// src/p2p/infrastructure/protocol/handlers/GroupMessageHandler.hpp

#include "p2p/application/group/GroupService.hpp"
#include "p2p/domain/protocol/IMessageHandler.hpp"

#include <memory>

namespace p2p {

class GroupMessageHandler : public IMessageHandler {
public:
    explicit GroupMessageHandler(
        std::shared_ptr<GroupService> groupService,
        std::shared_ptr<EventBus>     eventBus = nullptr) noexcept
        : groupService_{std::move(groupService)}, eventBus_{std::move(eventBus)} {}

    [[nodiscard]] Result<void> handle(const PeerId& sender, const Frame& frame) override;

private:
    std::shared_ptr<GroupService> groupService_;
    std::shared_ptr<EventBus>     eventBus_;
};

}  // namespace p2p
