#pragma once

// src/p2p/infrastructure/protocol/handlers/AckMessageHandler.hpp

#include "p2p/domain/delivery/IDeliveryManager.hpp"
#include "p2p/domain/protocol/IMessageHandler.hpp"

#include <memory>

namespace p2p {

class AckMessageHandler : public IMessageHandler {
public:
    explicit AckMessageHandler(std::shared_ptr<IDeliveryManager> deliveryManager) noexcept
        : deliveryManager_{std::move(deliveryManager)} {}

    [[nodiscard]] Result<void> handle(const PeerId& sender, const Frame& frame) override;

private:
    std::shared_ptr<IDeliveryManager> deliveryManager_;
};

}  // namespace p2p
