// src/p2p/infrastructure/protocol/handlers/GroupMessageHandler.cpp

#include "p2p/infrastructure/protocol/handlers/GroupMessageHandler.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/domain/events/MessageEvents.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

namespace p2p {

Result<void> GroupMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (!groupService_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No group service configured"));
    }

    auto envRes = ProtoConverter::deserializeEnvelope(frame.payload);
    if (!envRes.has_value()) return std::unexpected(envRes.error());

    GroupId gId;
    std::copy_n(envRes->conversationId.value.begin(), 16, gId.value.begin());

    auto plainRes = groupService_->keyManager()->decryptPayload(gId, envRes->payload);
    if (!plainRes.has_value()) return std::unexpected(plainRes.error());

    std::string text(
        reinterpret_cast<const char*>(plainRes->data()),
        plainRes->size()
    );

    Message msg;
    msg.messageId = envRes->messageId;
    msg.conversationId = envRes->conversationId;
    msg.sender = sender;
    msg.content.text = std::move(text);
    msg.timestamp = envRes->timestamp;

    if (eventBus_) {
        eventBus_->publish(MessageReceivedEvent{msg, msg.timestamp});
    }

    return {};
}

}  // namespace p2p
