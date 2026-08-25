// src/p2p/application/events/EventBus.cpp

#include "p2p/application/events/EventBus.hpp"

namespace p2p {

EventBus::EventBus(std::shared_ptr<TaskExecutor> executor) noexcept
    : executor_{std::move(executor)} {}

SubscriptionId EventBus::subscribeRaw(
    std::type_index type,
    std::function<void(const DomainEvent&)> handler) {
    SubscriptionId id{nextSubId_++};
    std::lock_guard lock(mutex_);
    subscriptions_[type].push_back(HandlerEntry{id, std::move(handler)});
    return id;
}

void EventBus::unsubscribe(SubscriptionId id) {
    std::lock_guard lock(mutex_);
    for (auto& [type, entries] : subscriptions_) {
        for (auto it = entries.begin(); it != entries.end(); ++it) {
            if (it->id.value == id.value) {
                entries.erase(it);
                return;
            }
        }
    }
}

}  // namespace p2p
