#pragma once

// src/p2p/application/delivery/DeliveryRouter.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/delivery/IDeliveryStrategy.hpp"
#include "p2p/domain/messaging/MessageEnvelope.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionManager.hpp"
#include "p2p/ports/persistence/IOfflineMessageStore.hpp"

#include <memory>

namespace p2p {

class DeliveryRouter {
public:
    DeliveryRouter(
        std::shared_ptr<ConnectionManager>    cm,
        std::shared_ptr<IDeliveryStrategy>    directStrategy,
        std::shared_ptr<IDeliveryStrategy>    relayStrategy,
        std::shared_ptr<IOfflineMessageStore> offlineStore) noexcept;

    [[nodiscard]] Result<void> route(const MessageEnvelope& envelope, const PeerId& peerId);

private:
    std::shared_ptr<ConnectionManager>    cm_;
    std::shared_ptr<IDeliveryStrategy>    directStrategy_;
    std::shared_ptr<IDeliveryStrategy>    relayStrategy_;
    std::shared_ptr<IOfflineMessageStore> offlineStore_;
};

}  // namespace p2p
