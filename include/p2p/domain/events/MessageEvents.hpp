#pragma once

// include/p2p/domain/events/MessageEvents.hpp

#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/delivery/DeliveryState.hpp"
#include "p2p/domain/events/DomainEvent.hpp"
#include "p2p/domain/messaging/Message.hpp"

namespace p2p {

class MessageReceivedEvent : public DomainEvent {
public:
    Message   message;
    Timestamp eventTimestamp{Timestamp::now()};

    MessageReceivedEvent() noexcept = default;
    explicit MessageReceivedEvent(Message msg, Timestamp ts = Timestamp::now()) noexcept
        : message{std::move(msg)}, eventTimestamp{ts} {}

    [[nodiscard]] Timestamp        timestamp() const noexcept override { return eventTimestamp; }
    [[nodiscard]] std::string_view eventType() const noexcept override { return "MessageReceivedEvent"; }
};

class MessageDeliveryUpdatedEvent : public DomainEvent {
public:
    MessageId     messageId;
    PeerId        peerId;
    DeliveryState state{DeliveryState::PENDING};
    Timestamp     eventTimestamp{Timestamp::now()};

    MessageDeliveryUpdatedEvent() noexcept = default;
    MessageDeliveryUpdatedEvent(MessageId mId, PeerId pId, DeliveryState s, Timestamp ts = Timestamp::now()) noexcept
        : messageId{std::move(mId)}, peerId{std::move(pId)}, state{s}, eventTimestamp{ts} {}

    [[nodiscard]] Timestamp        timestamp() const noexcept override { return eventTimestamp; }
    [[nodiscard]] std::string_view eventType() const noexcept override { return "MessageDeliveryUpdatedEvent"; }
};

}  // namespace p2p
