#pragma once

// src/p2p/infrastructure/protocol/handlers/TypingMessageHandler.hpp

#include "p2p/domain/messaging/IMessagingService.hpp"
#include "p2p/domain/protocol/IMessageHandler.hpp"

#include <memory>

namespace p2p {

class TypingMessageHandler : public IMessageHandler {
public:
    explicit TypingMessageHandler(std::shared_ptr<IMessagingService> messaging) noexcept
        : messaging_{std::move(messaging)} {}

    [[nodiscard]] Result<void> handle(const PeerId& sender, const Frame& frame) override;

private:
    std::shared_ptr<IMessagingService> messaging_;
};

}  // namespace p2p
