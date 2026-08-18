#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include <unordered_map>
#include <vector>

namespace p2p::domain {

struct Ack {
    common::MessageId messageId{};
    common::AckType ackType{common::AckType::Delivered};
    common::PeerId sender{};
    common::Timestamp timestamp{};

    [[nodiscard]] constexpr bool operator==(const Ack& other) const noexcept = default;
};

class DeliveryRecord {
public:
    common::MessageId messageId{};
    common::Timestamp updatedAt{};

    DeliveryRecord() = default;
    explicit DeliveryRecord(const common::MessageId& id, const std::vector<common::PeerId>& targets)
        : messageId(id), updatedAt(common::Timestamp::now()) {
        for (const auto& peer : targets) {
            peerStates_[peer] = common::DeliveryState::Pending;
        }
    }

    common::Result<void> transition(const common::PeerId& peerId, common::DeliveryState next) {
        auto it = peerStates_.find(peerId);
        if (it == peerStates_.end()) {
            return common::Error(common::ErrorCode::NotFound, "PeerId not found in delivery record");
        }
        it->second = next;
        updatedAt = common::Timestamp::now();
        return common::Result<void>::ok();
    }

    [[nodiscard]] common::DeliveryState getState(const common::PeerId& peerId) const {
        auto it = peerStates_.find(peerId);
        if (it == peerStates_.end()) {
            return common::DeliveryState::Pending;
        }
        return it->second;
    }

    [[nodiscard]] const std::unordered_map<common::PeerId, common::DeliveryState>& peerStates() const noexcept {
        return peerStates_;
    }

private:
    std::unordered_map<common::PeerId, common::DeliveryState> peerStates_{};
};

} // namespace p2p::domain
