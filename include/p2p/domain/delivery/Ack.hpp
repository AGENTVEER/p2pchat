#pragma once

// include/p2p/domain/delivery/Ack.hpp

#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"

#include <cstdint>

namespace p2p {

enum class AckType : std::uint8_t {
    DELIVERED = 0,
    READ      = 1,
};

struct Ack {
    MessageId messageId;
    AckType   ackType{AckType::DELIVERED};
    PeerId    sender;
    Timestamp timestamp;

    Ack() noexcept = default;
    Ack(MessageId msgId, AckType type, PeerId snd, Timestamp ts) noexcept
        : messageId{msgId}, ackType{type}, sender{snd}, timestamp{ts} {}

    bool operator==(const Ack&) const noexcept = default;
};

}  // namespace p2p
