#pragma once

// include/p2p/domain/events/IEventSubscriber.hpp

#include "p2p/domain/events/DomainEvent.hpp"

#include <functional>
#include <typeindex>

namespace p2p {

template <typename T>
using EventHandler = std::function<void(const T&)>;

class IEventSubscriber {
public:
    virtual ~IEventSubscriber() noexcept = default;

    virtual SubscriptionId subscribeRaw(std::type_index type, std::function<void(const DomainEvent&)> handler) = 0;
    virtual void           unsubscribe(SubscriptionId id) = 0;

    template <typename T>
    SubscriptionId subscribe(EventHandler<T> handler) {
        return subscribeRaw(std::type_index(typeid(T)), [h = std::move(handler)](const DomainEvent& ev) {
            if (const auto* concrete = dynamic_cast<const T*>(&ev)) {
                h(*concrete);
            }
        });
    }
};

}  // namespace p2p
