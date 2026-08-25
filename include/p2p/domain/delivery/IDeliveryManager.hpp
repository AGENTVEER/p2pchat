#pragma once

// include/p2p/domain/delivery/IDeliveryManager.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/delivery/Ack.hpp"
#include "p2p/domain/messaging/MessageEnvelope.hpp"

#include <span>

namespace p2p {

class IDeliveryManager {
public:
    virtual ~IDeliveryManager() noexcept = default;

    [[nodiscard]] virtual Result<void> deliver(const MessageEnvelope& envelope, std::span<const PeerId> targets) = 0;
    virtual void handleAck(const Ack& ack) = 0;
};

}  // namespace p2p
