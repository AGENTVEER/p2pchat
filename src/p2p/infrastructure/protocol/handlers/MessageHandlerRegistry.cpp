// src/p2p/infrastructure/protocol/handlers/MessageHandlerRegistry.cpp

#include "p2p/infrastructure/protocol/handlers/MessageHandlerRegistry.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

MessageHandlerRegistry::MessageHandlerRegistry(std::shared_ptr<TaskExecutor> executor) noexcept
    : executor_{std::move(executor)} {}

void MessageHandlerRegistry::registerHandler(MessageType type, std::shared_ptr<IMessageHandler> handler) {
    std::lock_guard lock(mutex_);
    handlers_[type] = std::move(handler);
}

Result<void> MessageHandlerRegistry::dispatch(const PeerId& sender, const Frame& frame) {
    std::shared_ptr<IMessageHandler> handler;
    {
        std::lock_guard lock(mutex_);
        auto it = handlers_.find(frame.header.type);
        if (it != handlers_.end()) {
            handler = it->second;
        }
    }

    if (!handler) {
        return std::unexpected(Error::make(
            ErrorCode::NotFound,
            "No registered handler for message type: " + std::string{toString(frame.header.type)}
        ));
    }

    return handler->handle(sender, frame);
}

void MessageHandlerRegistry::onFrameReceived(const PeerId& peerId, const Frame& frame) {
    if (executor_) {
        // Offload frame processing from networking thread to TaskExecutor work queue
        executor_->submit([this, peerId, frame] {
            (void)dispatch(peerId, frame);
        });
    } else {
        (void)dispatch(peerId, frame);
    }
}

void MessageHandlerRegistry::onDisconnected(const PeerId& /*peerId*/) {}

void MessageHandlerRegistry::onError(const PeerId& /*peerId*/, const Error& /*error*/) {}

}  // namespace p2p
