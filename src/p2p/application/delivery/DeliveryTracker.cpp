// src/p2p/application/delivery/DeliveryTracker.cpp

#include "p2p/application/delivery/DeliveryTracker.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

void DeliveryTracker::track(const MessageId& msgId, std::span<const PeerId> targets) {
    std::lock_guard lock(mutex_);
    records_.emplace(msgId, DeliveryRecord{msgId, targets});
}

void DeliveryTracker::ack(const MessageId& msgId, const PeerId& peerId, AckType type) {
    std::lock_guard lock(mutex_);
    auto it = records_.find(msgId);
    if (it != records_.end()) {
        DeliveryState next = (type == AckType::READ) ? DeliveryState::READ : DeliveryState::DELIVERED;
        (void)it->second.transition(peerId, next);
    }
}

void DeliveryTracker::timeout(const MessageId& msgId, const PeerId& peerId) {
    std::lock_guard lock(mutex_);
    auto it = records_.find(msgId);
    if (it != records_.end()) {
        (void)it->second.transition(peerId, DeliveryState::EXPIRED);
    }
}

Result<DeliveryRecord> DeliveryTracker::getRecord(const MessageId& msgId) const {
    std::lock_guard lock(mutex_);
    auto it = records_.find(msgId);
    if (it == records_.end()) {
        return std::unexpected(Error::make(ErrorCode::NotFound, "No delivery record for message"));
    }
    return it->second;
}

}  // namespace p2p
