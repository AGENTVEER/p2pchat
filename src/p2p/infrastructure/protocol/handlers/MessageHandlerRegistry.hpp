#pragma once

// src/p2p/infrastructure/protocol/handlers/MessageHandlerRegistry.hpp

#include "p2p/application/events/TaskExecutor.hpp"
#include "p2p/common/Result.hpp"
#include "p2p/domain/connection/IConnectionListener.hpp"
#include "p2p/domain/protocol/IMessageHandler.hpp"
#include "p2p/domain/protocol/MessageType.hpp"

#include <map>
#include <memory>
#include <mutex>

namespace p2p {

class MessageHandlerRegistry : public IConnectionListener {
public:
    explicit MessageHandlerRegistry(std::shared_ptr<TaskExecutor> executor) noexcept;

    void registerHandler(MessageType type, std::shared_ptr<IMessageHandler> handler);
    [[nodiscard]] Result<void> dispatch(const PeerId& sender, const Frame& frame);

    // IConnectionListener overrides
    void onFrameReceived(const PeerId& peerId, const Frame& frame) override;
    void onDisconnected(const PeerId& peerId) override;
    void onError(const PeerId& peerId, const Error& error) override;

private:
    std::shared_ptr<TaskExecutor>                        executor_;
    mutable std::mutex                                   mutex_;
    std::map<MessageType, std::shared_ptr<IMessageHandler>> handlers_;
};

}  // namespace p2p
