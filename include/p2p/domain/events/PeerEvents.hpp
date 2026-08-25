#pragma once

// include/p2p/domain/events/PeerConnectedEvent.hpp

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/events/DomainEvent.hpp"

namespace p2p {

class PeerConnectedEvent : public DomainEvent {
public:
    PeerId    peerId;
    Timestamp eventTimestamp{Timestamp::now()};

    PeerConnectedEvent() noexcept = default;
    explicit PeerConnectedEvent(PeerId id, Timestamp ts = Timestamp::now()) noexcept
        : peerId{std::move(id)}, eventTimestamp{ts} {}

    [[nodiscard]] Timestamp        timestamp() const noexcept override { return eventTimestamp; }
    [[nodiscard]] std::string_view eventType() const noexcept override { return "PeerConnectedEvent"; }
};

class PeerDisconnectedEvent : public DomainEvent {
public:
    PeerId    peerId;
    Timestamp eventTimestamp{Timestamp::now()};

    PeerDisconnectedEvent() noexcept = default;
    explicit PeerDisconnectedEvent(PeerId id, Timestamp ts = Timestamp::now()) noexcept
        : peerId{std::move(id)}, eventTimestamp{ts} {}

    [[nodiscard]] Timestamp        timestamp() const noexcept override { return eventTimestamp; }
    [[nodiscard]] std::string_view eventType() const noexcept override { return "PeerDisconnectedEvent"; }
};

}  // namespace p2p
