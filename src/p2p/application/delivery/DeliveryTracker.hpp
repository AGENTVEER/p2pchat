#pragma once

// src/p2p/application/delivery/DeliveryTracker.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/delivery/Ack.hpp"
#include "p2p/domain/delivery/DeliveryRecord.hpp"

#include <map>
#include <mutex>
#include <span>

namespace p2p {

/// Thread-safe delivery tracker: mutex guards the MessageId -> DeliveryRecord map.
class DeliveryTracker {
public:
    DeliveryTracker() = default;

    void track(const MessageId& msgId, std::span<const PeerId> targets);
    void ack(const MessageId& msgId, const PeerId& peerId, AckType type);
    void timeout(const MessageId& msgId, const PeerId& peerId);
    [[nodiscard]] Result<DeliveryRecord> getRecord(const MessageId& msgId) const;

private:
    mutable std::mutex              mutex_;
    std::map<MessageId, DeliveryRecord> records_;
};

}  // namespace p2p
