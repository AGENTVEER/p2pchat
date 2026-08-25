#pragma once

// include/p2p/domain/delivery/DeliveryRecord.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/delivery/DeliveryState.hpp"

#include <map>
#include <mutex>
#include <span>

namespace p2p {

/// Tracks the per-peer delivery state machine for a single message.
/// Valid transitions:
/// PENDING -> SENDING -> SENT -> DELIVERED -> READ
/// Any state -> FAILED / EXPIRED
class DeliveryRecord {
public:
    explicit DeliveryRecord(MessageId msgId, std::span<const PeerId> targets) noexcept;
    DeliveryRecord() noexcept = default;

    // Move & copy
    DeliveryRecord(const DeliveryRecord& other);
    DeliveryRecord& operator=(const DeliveryRecord& other);
    DeliveryRecord(DeliveryRecord&& other) noexcept;
    DeliveryRecord& operator=(DeliveryRecord&& other) noexcept;

    [[nodiscard]] MessageId messageId() const noexcept;
    [[nodiscard]] Timestamp updatedAt() const noexcept;

    /// Attempt a legal state transition for target peer.
    [[nodiscard]] Result<void> transition(const PeerId& peerId, DeliveryState next);

    /// Get current state for peer. Returns PENDING if not tracked.
    [[nodiscard]] DeliveryState getState(const PeerId& peerId) const;

    /// Returns a copy of the peer state map.
    [[nodiscard]] std::map<PeerId, DeliveryState> allStates() const;

private:
    mutable std::mutex              mutex_;
    MessageId                       messageId_;
    std::map<PeerId, DeliveryState> peerStates_;
    Timestamp                       updatedAt_{Timestamp::now()};

    [[nodiscard]] static bool isValidTransition(DeliveryState from, DeliveryState to) noexcept;
};

}  // namespace p2p
