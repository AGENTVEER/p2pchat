// src/p2p/infrastructure/protocol/handlers/TypingMessageHandler.cpp

#include "p2p/infrastructure/protocol/handlers/TypingMessageHandler.hpp"
#include "p2p/common/Error.hpp"
#include "messaging.pb.h"

namespace p2p {

Result<void> TypingMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (!messaging_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No messaging service configured"));
    }

    proto::TypingProto proto;
    if (!proto.ParseFromArray(frame.payload.data(), static_cast<int>(frame.payload.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse Typing proto"));
    }

    if (proto.conversation_id().size() != 16) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid conversation ID in Typing"));
    }

    ConversationId convId;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.conversation_id().data()), 16, convId.value.begin());

    messaging_->handleTyping(convId, sender, proto.is_typing());
    return {};
}

}  // namespace p2p
