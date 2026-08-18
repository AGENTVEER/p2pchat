#pragma once

#include "p2p/domain/messaging/Messaging.hpp"
#include "p2p/common/types/Types.hpp"
#include "p2p/runtime/TaskExecutor.hpp"
#include <functional>
#include <vector>
#include <unordered_map>
#include <typeindex>
#include <mutex>
#include <memory>

namespace p2p::events {

struct PeerConnectedEvent {
    common::PeerId peerId;
    common::Timestamp timestamp{common::Timestamp::now()};
};

struct PeerDisconnectedEvent {
    common::PeerId peerId;
    common::Timestamp timestamp{common::Timestamp::now()};
};

struct MessageReceivedEvent {
    domain::Message message;
    common::Timestamp timestamp{common::Timestamp::now()};
};

struct MessageDeliveryUpdatedEvent {
    common::MessageId messageId;
    common::PeerId peerId;
    common::DeliveryState state;
    common::Timestamp timestamp{common::Timestamp::now()};
};

struct FileTransferUpdatedEvent {
    common::TransferId transferId;
    common::TransferStatus status;
    uint32_t chunksDone;
    common::Timestamp timestamp{common::Timestamp::now()};
};

struct GroupKeyRotatedEvent {
    common::GroupId groupId;
    int keyVersion;
    common::Timestamp timestamp{common::Timestamp::now()};
};

using SubscriptionId = uint64_t;

class IEventSubscriber {
public:
    virtual ~IEventSubscriber() = default;
};

class EventBus : public IEventSubscriber {
public:
    explicit EventBus(std::shared_ptr<runtime::TaskExecutor> executor)
        : executor_(std::move(executor)) {}

    template <typename T>
    SubscriptionId subscribe(std::function<void(const T&)> handler) {
        std::lock_guard<std::mutex> lock(mutex_);
        SubscriptionId id = nextId_++;
        auto type = std::type_index(typeid(T));

        handlers_[type].push_back([handler, id](const void* eventPtr) {
            handler(*static_cast<const T*>(eventPtr));
        });
        return id;
    }

    template <typename T>
    void publish(const T& event) {
        std::vector<std::function<void(const void*)>> targetHandlers;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = handlers_.find(std::type_index(typeid(T)));
            if (it != handlers_.end()) {
                targetHandlers = it->second;
            }
        }

        if (targetHandlers.empty()) return;

        auto eventCopy = std::make_shared<T>(event);
        executor_->submit([targetHandlers, eventCopy]() {
            for (const auto& h : targetHandlers) {
                h(eventCopy.get());
            }
        });
    }

private:
    std::shared_ptr<runtime::TaskExecutor> executor_;
    std::mutex mutex_;
    SubscriptionId nextId_{1};
    std::unordered_map<std::type_index, std::vector<std::function<void(const void*)>>> handlers_;
};

} // namespace p2p::events
