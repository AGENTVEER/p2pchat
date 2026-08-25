#pragma once

// src/p2p/application/delivery/DirectDeliveryStrategy.hpp

#include "p2p/domain/delivery/IDeliveryStrategy.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionManager.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

#include <memory>

namespace p2p {

class DirectDeliveryStrategy : public IDeliveryStrategy {
public:
    explicit DirectDeliveryStrategy(std::shared_ptr<ConnectionManager> cm) noexcept
        : cm_{std::move(cm)} {}

    [[nodiscard]] bool         isAvailable(const PeerId& peerId) const override;
    [[nodiscard]] Result<void> deliver(const MessageEnvelope& envelope, const PeerId& peerId) override;

private:
    std::shared_ptr<ConnectionManager> cm_;
};

class RelayDeliveryStrategy : public IDeliveryStrategy {
public:
    explicit RelayDeliveryStrategy(std::shared_ptr<ConnectionManager> cm) noexcept
        : cm_{std::move(cm)} {}

    [[nodiscard]] bool         isAvailable(const PeerId& peerId) const override;
    [[nodiscard]] Result<void> deliver(const MessageEnvelope& envelope, const PeerId& peerId) override;

private:
    std::shared_ptr<ConnectionManager> cm_;
};

}  // namespace p2p
