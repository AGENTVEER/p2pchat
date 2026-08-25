#pragma once

// src/p2p/application/events/EventBus.hpp

#include "p2p/application/events/TaskExecutor.hpp"
#include "p2p/domain/events/DomainEvent.hpp"
#include "p2p/domain/events/IEventSubscriber.hpp"

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <typeindex>
#include <vector>

namespace p2p {

class EventBus : public IEventSubscriber {
public:
    explicit EventBus(std::shared_ptr<TaskExecutor> executor) noexcept;

    SubscriptionId subscribeRaw(
        std::type_index type,
        std::function<void(const DomainEvent&)> handler) override;

    void unsubscribe(SubscriptionId id) override;

    template <typename T>
    void publish(T event) {
        auto sharedEvent = std::make_shared<T>(std::move(event));
        std::vector<std::function<void(const DomainEvent&)>> handlers;
        {
            std::lock_guard lock(mutex_);
            auto it = subscriptions_.find(std::type_index(typeid(T)));
            if (it != subscriptions_.end()) {
                for (const auto& entry : it->second) {
                    handlers.push_back(entry.handler);
                }
            }
        }

        for (auto& h : handlers) {
            if (executor_) {
                executor_->submit([h, sharedEvent] {
                    h(*sharedEvent);
                });
            } else {
                h(*sharedEvent);
            }
        }
    }

private:
    struct HandlerEntry {
        SubscriptionId                         id;
        std::function<void(const DomainEvent&)> handler;
    };

    std::shared_ptr<TaskExecutor>                      executor_;
    mutable std::mutex                                 mutex_;
    std::map<std::type_index, std::vector<HandlerEntry>> subscriptions_;
    std::atomic<std::uint64_t>                         nextSubId_{1};
};

}  // namespace p2p
