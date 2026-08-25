#pragma once

// include/p2p/domain/delivery/IDeliveryStrategy.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/messaging/MessageEnvelope.hpp"

namespace p2p {

/// Strategy interface for routing envelopes (direct TCP/UDP connection, relay, etc.).
class IDeliveryStrategy {
public:
    virtual ~IDeliveryStrategy() noexcept = default;

    [[nodiscard]] virtual bool isAvailable(const PeerId& peerId) const = 0;
    [[nodiscard]] virtual Result<void> deliver(const MessageEnvelope& envelope, const PeerId& peerId) = 0;
};

}  // namespace p2p
