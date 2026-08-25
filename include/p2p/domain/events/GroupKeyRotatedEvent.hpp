#pragma once

// include/p2p/domain/events/GroupKeyRotatedEvent.hpp

#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/events/DomainEvent.hpp"

namespace p2p {

class GroupKeyRotatedEvent : public DomainEvent {
public:
    GroupId   groupId;
    int       keyVersion{1};
    Timestamp eventTimestamp{Timestamp::now()};

    GroupKeyRotatedEvent() noexcept = default;
    GroupKeyRotatedEvent(GroupId gId, int kv, Timestamp ts = Timestamp::now()) noexcept
        : groupId{std::move(gId)}, keyVersion{kv}, eventTimestamp{ts} {}

    [[nodiscard]] Timestamp        timestamp() const noexcept override { return eventTimestamp; }
    [[nodiscard]] std::string_view eventType() const noexcept override { return "GroupKeyRotatedEvent"; }
};

}  // namespace p2p
