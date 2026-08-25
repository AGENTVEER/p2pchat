// src/p2p/application/delivery/DeliveryManager.cpp

#include "p2p/application/delivery/DeliveryManager.hpp"
#include "p2p/domain/events/MessageEvents.hpp"

namespace p2p {

DeliveryManager::DeliveryManager(
    std::shared_ptr<DeliveryTracker> tracker,
    std::shared_ptr<DeliveryRouter>  router,
    std::shared_ptr<EventBus>        eventBus) noexcept
    : tracker_{std::move(tracker)},
      router_{std::move(router)},
      eventBus_{std::move(eventBus)} {}

Result<void> DeliveryManager::deliver(const MessageEnvelope& envelope, std::span<const PeerId> targets) {
    if (tracker_) {
        tracker_->track(envelope.messageId, targets);
    }

    for (const auto& target : targets) {
        if (router_) {
            (void)router_->route(envelope, target);
        }
    }
    return {};
}

void DeliveryManager::handleAck(const Ack& ack) {
    if (tracker_) {
        tracker_->ack(ack.messageId, ack.sender, ack.ackType);
    }

    if (eventBus_) {
        DeliveryState state = (ack.ackType == AckType::READ) ? DeliveryState::READ : DeliveryState::DELIVERED;
        eventBus_->publish(MessageDeliveryUpdatedEvent{ack.messageId, ack.sender, state, ack.timestamp});
    }
}

}  // namespace p2p
