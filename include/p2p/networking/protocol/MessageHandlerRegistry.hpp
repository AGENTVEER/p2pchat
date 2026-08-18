#pragma once

#include "p2p/networking/protocol/Frame.hpp"
#include "p2p/networking/connection/Connection.hpp"
#include "p2p/application/services/Services.hpp"
#include "p2p/application/file_transfer/FileTransfer.hpp"
#include "p2p/runtime/TaskExecutor.hpp"
#include <unordered_map>
#include <memory>
#include <mutex>

namespace p2p::networking {

class IMessageHandler {
public:
    virtual ~IMessageHandler() = default;
    virtual common::Result<void> handle(const common::PeerId& peerId, const Frame& frame) = 0;
};

class ChatMessageHandler : public IMessageHandler {
public:
    explicit ChatMessageHandler(std::shared_ptr<application::IMessagingService> messaging)
        : messaging_(std::move(messaging)) {}

    common::Result<void> handle(const common::PeerId& peerId, const Frame& frame) override {
        domain::MessageEnvelope env;
        env.sender = peerId;
        env.type = common::MessageType::Chat;
        env.payload = frame.payload;
        env.timestamp = common::Timestamp::now();

        messaging_->handleMessage(env);
        return common::Result<void>::ok();
    }

private:
    std::shared_ptr<application::IMessagingService> messaging_;
};

class AckMessageHandler : public IMessageHandler {
public:
    explicit AckMessageHandler(std::shared_ptr<application::IDeliveryManager> deliveryManager)
        : deliveryManager_(std::move(deliveryManager)) {}

    common::Result<void> handle(const common::PeerId& peerId, const Frame& frame) override {
        domain::Ack ack;
        ack.sender = peerId;
        ack.ackType = common::AckType::Delivered;
        ack.timestamp = common::Timestamp::now();

        if (frame.payload.size() >= 16) {
            std::memcpy(ack.messageId.rawData(), frame.payload.data(), 16);
        }
        deliveryManager_->handleAck(ack);
        return common::Result<void>::ok();
    }

private:
    std::shared_ptr<application::IDeliveryManager> deliveryManager_;
};

class FileMessageHandler : public IMessageHandler {
public:
    explicit FileMessageHandler(std::shared_ptr<application::IFileTransferReceiver> receiver)
        : receiver_(std::move(receiver)) {}

    common::Result<void> handle(const common::PeerId& peerId, const Frame& frame) override {
        if (frame.header.type == common::MessageType::FileOffer) {
            domain::FileOffer offer;
            if (frame.payload.size() >= 16) {
                std::memcpy(offer.transferId.rawData(), frame.payload.data(), 16);
            }
            return receiver_->handleOffer(offer, peerId);
        } else if (frame.header.type == common::MessageType::FileChunk) {
            domain::FileChunk chunk;
            if (frame.payload.size() >= 20) {
                std::memcpy(chunk.transferId.rawData(), frame.payload.data(), 16);
                std::memcpy(&chunk.index, frame.payload.data() + 16, 4);
                chunk.data.assign(frame.payload.begin() + 20, frame.payload.end());
            }
            return receiver_->handleChunk(chunk, peerId);
        }
        return common::Result<void>::ok();
    }

private:
    std::shared_ptr<application::IFileTransferReceiver> receiver_;
};

class SystemMessageHandler : public IMessageHandler {
public:
    explicit SystemMessageHandler(std::shared_ptr<ConnectionManager> cm) : cm_(std::move(cm)) {}

    common::Result<void> handle(const common::PeerId& peerId, const Frame& frame) override {
        if (frame.header.type == common::MessageType::Ping) {
            Frame pongFrame;
            pongFrame.header.type = common::MessageType::Pong;
            cm_->send(peerId, pongFrame);
        }
        return common::Result<void>::ok();
    }

private:
    std::shared_ptr<ConnectionManager> cm_;
};

class MessageHandlerRegistry : public IConnectionListener {
public:
    explicit MessageHandlerRegistry(std::shared_ptr<runtime::TaskExecutor> executor)
        : executor_(std::move(executor)) {}

    void registerHandler(common::MessageType type, std::shared_ptr<IMessageHandler> handler) {
        std::lock_guard<std::mutex> lock(mutex_);
        handlers_[type] = std::move(handler);
    }

    void onFrameReceived(const common::PeerId& peerId, const Frame& frame) override {
        std::shared_ptr<IMessageHandler> handler;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = handlers_.find(frame.header.type);
            if (it != handlers_.end()) {
                handler = it->second;
            }
        }

        if (handler) {
            executor_->submit([handler, peerId, frame]() {
                handler->handle(peerId, frame);
            });
        }
    }

    void onDisconnected(const common::PeerId& /*peerId*/) override {}
    void onError(const common::PeerId& /*peerId*/, const common::Error& /*error*/) override {}

private:
    std::shared_ptr<runtime::TaskExecutor> executor_;
    mutable std::mutex mutex_;
    std::unordered_map<common::MessageType, std::shared_ptr<IMessageHandler>> handlers_;
};

} // namespace p2p::networking
