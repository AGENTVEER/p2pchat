// src/p2p/infrastructure/protocol/handlers/ChatMessageHandler.cpp

#include "p2p/infrastructure/protocol/handlers/ChatMessageHandler.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

namespace p2p {

Result<void> ChatMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (!messaging_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No messaging service configured"));
    }

    auto envRes = ProtoConverter::deserializeEnvelope(frame.payload);
    if (!envRes.has_value()) {
        return std::unexpected(envRes.error());
    }

    if (envRes->sender != sender) {
        return std::unexpected(Error::make(ErrorCode::AuthenticationFailed, "Sender mismatch in message envelope"));
    }

    messaging_->handleMessage(*envRes);
    return {};
}

}  // namespace p2p
