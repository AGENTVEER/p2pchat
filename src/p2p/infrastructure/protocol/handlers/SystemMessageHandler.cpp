// src/p2p/infrastructure/protocol/handlers/SystemMessageHandler.cpp

#include "p2p/infrastructure/protocol/handlers/SystemMessageHandler.hpp"

namespace p2p {

Result<void> SystemMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (frame.header.type == MessageType::PING) {
        if (connectionManager_) {
            Frame pongFrame;
            pongFrame.header.type = MessageType::PONG;
            (void)connectionManager_->send(sender, pongFrame);
        }
    }
    return {};
}

}  // namespace p2p
