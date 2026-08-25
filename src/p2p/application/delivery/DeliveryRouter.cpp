// src/p2p/application/delivery/DeliveryRouter.cpp

#include "p2p/application/delivery/DeliveryRouter.hpp"

namespace p2p {

DeliveryRouter::DeliveryRouter(
    std::shared_ptr<ConnectionManager>    cm,
    std::shared_ptr<IDeliveryStrategy>    directStrategy,
    std::shared_ptr<IDeliveryStrategy>    relayStrategy,
    std::shared_ptr<IOfflineMessageStore> offlineStore) noexcept
    : cm_{std::move(cm)},
      directStrategy_{std::move(directStrategy)},
      relayStrategy_{std::move(relayStrategy)},
      offlineStore_{std::move(offlineStore)} {}

Result<void> DeliveryRouter::route(const MessageEnvelope& envelope, const PeerId& peerId) {
    if (directStrategy_ && directStrategy_->isAvailable(peerId)) {
        auto res = directStrategy_->deliver(envelope, peerId);
        if (res.has_value()) return {};
    }

    if (relayStrategy_ && relayStrategy_->isAvailable(peerId)) {
        auto res = relayStrategy_->deliver(envelope, peerId);
        if (res.has_value()) return {};
    }

    // All online strategies exhausted -> store for deferred delivery
    if (offlineStore_) {
        return offlineStore_->store(peerId, envelope);
    }

    return {};
}

}  // namespace p2p
