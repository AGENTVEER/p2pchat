// src/p2p/application/messaging/MessagingService.cpp

#include "p2p/application/messaging/MessagingService.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/domain/events/MessageEvents.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

namespace p2p {

MessagingService::MessagingService(
    PeerId                                  selfId,
    std::shared_ptr<IMessageRepository>      messageRepo,
    std::shared_ptr<IConversationRepository> conversationRepo,
    std::shared_ptr<IDeliveryManager>        deliveryManager,
    std::shared_ptr<EventBus>                eventBus) noexcept
    : selfId_{std::move(selfId)},
      messageRepo_{std::move(messageRepo)},
      conversationRepo_{std::move(conversationRepo)},
      deliveryManager_{std::move(deliveryManager)},
      eventBus_{std::move(eventBus)} {}

Result<MessageId> MessagingService::sendMessage(const PeerId& peerId, std::string text) {
    std::array<PeerId, 2> participants{selfId_, peerId};
    auto convRes = conversationRepo_->findByParticipants(participants);

    ConversationId convId;
    if (convRes.has_value()) {
        convId = convRes->conversationId;
    } else {
        convId = ConversationId::generate();
        Conversation newConv;
        newConv.conversationId = convId;
        newConv.participants = {selfId_, peerId};
        newConv.createdAt = Timestamp::now();
        (void)conversationRepo_->save(newConv);
    }

    Message msg;
    msg.messageId = MessageId::generate();
    msg.conversationId = convId;
    msg.sender = selfId_;
    msg.content.text = text;
    msg.timestamp = Timestamp::now();

    (void)messageRepo_->save(msg);

    // Create wire envelope
    auto serializedMsg = ProtoConverter::serializeMessage(msg);
    if (!serializedMsg.has_value()) {
        return std::unexpected(serializedMsg.error());
    }

    MessageEnvelope envelope;
    envelope.messageId = msg.messageId;
    envelope.sender = selfId_;
    envelope.conversationId = convId;
    envelope.type = MessageType::CHAT;
    envelope.timestamp = msg.timestamp;
    envelope.payload = std::move(*serializedMsg);

    std::array<PeerId, 1> targets{peerId};
    if (deliveryManager_) {
        (void)deliveryManager_->deliver(envelope, targets);
    }

    return msg.messageId;
}

void MessagingService::handleMessage(const MessageEnvelope& envelope) {
    auto msgRes = ProtoConverter::deserializeMessage(envelope.payload);
    if (!msgRes.has_value()) return;

    auto msg = *msgRes;
    (void)messageRepo_->save(msg);

    if (eventBus_) {
        eventBus_->publish(MessageReceivedEvent{msg, msg.timestamp});
    }
}

void MessagingService::sendTyping(const ConversationId& /*conversationId*/, bool /*isTyping*/) {
    // Typing notifications
}

void MessagingService::handleTyping(const ConversationId& /*convId*/, const PeerId& /*peerId*/, bool /*isTyping*/) {
    // Handle incoming typing indicator
}

}  // namespace p2p
