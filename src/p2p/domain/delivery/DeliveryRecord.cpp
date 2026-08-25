// src/p2p/domain/delivery/DeliveryRecord.cpp

#include "p2p/domain/delivery/DeliveryRecord.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

DeliveryRecord::DeliveryRecord(MessageId msgId, std::span<const PeerId> targets) noexcept
    : messageId_{std::move(msgId)}, updatedAt_{Timestamp::now()} {
    for (const auto& target : targets) {
        peerStates_[target] = DeliveryState::PENDING;
    }
}

DeliveryRecord::DeliveryRecord(const DeliveryRecord& other) {
    std::lock_guard lock(other.mutex_);
    messageId_ = other.messageId_;
    peerStates_ = other.peerStates_;
    updatedAt_ = other.updatedAt_;
}

DeliveryRecord& DeliveryRecord::operator=(const DeliveryRecord& other) {
    if (this != &other) {
        std::scoped_lock lock(mutex_, other.mutex_);
        messageId_ = other.messageId_;
        peerStates_ = other.peerStates_;
        updatedAt_ = other.updatedAt_;
    }
    return *this;
}

DeliveryRecord::DeliveryRecord(DeliveryRecord&& other) noexcept {
    std::lock_guard lock(other.mutex_);
    messageId_ = std::move(other.messageId_);
    peerStates_ = std::move(other.peerStates_);
    updatedAt_ = other.updatedAt_;
}

DeliveryRecord& DeliveryRecord::operator=(DeliveryRecord&& other) noexcept {
    if (this != &other) {
        std::scoped_lock lock(mutex_, other.mutex_);
        messageId_ = std::move(other.messageId_);
        peerStates_ = std::move(other.peerStates_);
        updatedAt_ = other.updatedAt_;
    }
    return *this;
}

MessageId DeliveryRecord::messageId() const noexcept {
    std::lock_guard lock(mutex_);
    return messageId_;
}

Timestamp DeliveryRecord::updatedAt() const noexcept {
    std::lock_guard lock(mutex_);
    return updatedAt_;
}

bool DeliveryRecord::isValidTransition(DeliveryState from, DeliveryState to) noexcept {
    if (from == to) return true;

    // Terminal states
    if (from == DeliveryState::FAILED || from == DeliveryState::EXPIRED) {
        return false;
    }

    // Any state can transition to FAILED or EXPIRED
    if (to == DeliveryState::FAILED || to == DeliveryState::EXPIRED) {
        return true;
    }

    switch (from) {
        case DeliveryState::PENDING:
            return to == DeliveryState::SENDING || to == DeliveryState::SENT;
        case DeliveryState::SENDING:
            return to == DeliveryState::SENT || to == DeliveryState::DELIVERED;
        case DeliveryState::SENT:
            return to == DeliveryState::DELIVERED || to == DeliveryState::READ;
        case DeliveryState::DELIVERED:
            return to == DeliveryState::READ;
        case DeliveryState::READ:
            return false; // READ is terminal for normal delivery
        default:
            return false;
    }
}

Result<void> DeliveryRecord::transition(const PeerId& peerId, DeliveryState next) {
    std::lock_guard lock(mutex_);
    auto it = peerStates_.find(peerId);
    if (it == peerStates_.end()) {
        peerStates_[peerId] = next;
        updatedAt_ = Timestamp::now();
        return {};
    }

    if (!isValidTransition(it->second, next)) {
        return std::unexpected(Error::make(
            ErrorCode::InvalidState,
            std::string{"Invalid delivery transition for peer: "} +
            std::string{toString(it->second)} + " -> " + std::string{toString(next)}
        ));
    }

    it->second = next;
    updatedAt_ = Timestamp::now();
    return {};
}

DeliveryState DeliveryRecord::getState(const PeerId& peerId) const {
    std::lock_guard lock(mutex_);
    auto it = peerStates_.find(peerId);
    if (it == peerStates_.end()) {
        return DeliveryState::PENDING;
    }
    return it->second;
}

std::map<PeerId, DeliveryState> DeliveryRecord::allStates() const {
    std::lock_guard lock(mutex_);
    return peerStates_;
}

}  // namespace p2p
