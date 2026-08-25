#pragma once

// src/p2p/application/messaging/MessagingService.hpp

#include "p2p/application/events/EventBus.hpp"
#include "p2p/domain/delivery/IDeliveryManager.hpp"
#include "p2p/domain/messaging/IMessagingService.hpp"
#include "p2p/ports/persistence/IConversationRepository.hpp"
#include "p2p/ports/persistence/IMessageRepository.hpp"

#include <memory>

namespace p2p {

class MessagingService : public IMessagingService, public ITypingNotifier {
public:
    MessagingService(
        PeerId                                  selfId,
        std::shared_ptr<IMessageRepository>      messageRepo,
        std::shared_ptr<IConversationRepository> conversationRepo,
        std::shared_ptr<IDeliveryManager>        deliveryManager,
        std::shared_ptr<EventBus>                eventBus) noexcept;

    [[nodiscard]] Result<MessageId> sendMessage(const PeerId& peerId, std::string text) override;
    void                            handleMessage(const MessageEnvelope& envelope) override;
    void                            sendTyping(const ConversationId& conversationId, bool isTyping) override;
    void                            handleTyping(const ConversationId& convId, const PeerId& peerId, bool isTyping) override;

private:
    PeerId                                  selfId_;
    std::shared_ptr<IMessageRepository>      messageRepo_;
    std::shared_ptr<IConversationRepository> conversationRepo_;
    std::shared_ptr<IDeliveryManager>        deliveryManager_;
    std::shared_ptr<EventBus>                eventBus_;
};

}  // namespace p2p
