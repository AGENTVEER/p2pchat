#pragma once

// src/p2p/application/delivery/DeliveryManager.hpp

#include "p2p/application/delivery/DeliveryRouter.hpp"
#include "p2p/application/delivery/DeliveryTracker.hpp"
#include "p2p/application/events/EventBus.hpp"
#include "p2p/domain/delivery/IDeliveryManager.hpp"

#include <memory>

namespace p2p {

class DeliveryManager : public IDeliveryManager {
public:
    DeliveryManager(
        std::shared_ptr<DeliveryTracker> tracker,
        std::shared_ptr<DeliveryRouter>  router,
        std::shared_ptr<EventBus>        eventBus = nullptr) noexcept;

    [[nodiscard]] Result<void> deliver(const MessageEnvelope& envelope, std::span<const PeerId> targets) override;
    void                       handleAck(const Ack& ack) override;

    [[nodiscard]] std::shared_ptr<DeliveryTracker> tracker() const noexcept { return tracker_; }

private:
    std::shared_ptr<DeliveryTracker> tracker_;
    std::shared_ptr<DeliveryRouter>  router_;
    std::shared_ptr<EventBus>        eventBus_;
};

}  // namespace p2p
