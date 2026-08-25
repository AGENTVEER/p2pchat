// src/p2p/infrastructure/protocol/handlers/AckMessageHandler.cpp

#include "p2p/infrastructure/protocol/handlers/AckMessageHandler.hpp"
#include "p2p/common/Error.hpp"
#include "messaging.pb.h"

namespace p2p {

Result<void> AckMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (!deliveryManager_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No delivery manager configured"));
    }

    proto::AckProto proto;
    if (!proto.ParseFromArray(frame.payload.data(), static_cast<int>(frame.payload.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse ACK proto"));
    }

    if (proto.message_id().size() != 16) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid message ID in ACK"));
    }

    MessageId msgId;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.message_id().data()), 16, msgId.value.begin());

    Ack ack;
    ack.messageId = msgId;
    ack.ackType = static_cast<AckType>(proto.ack_type());
    ack.sender = sender;
    ack.timestamp = Timestamp{proto.timestamp().epoch_ms()};

    deliveryManager_->handleAck(ack);
    return {};
}

}  // namespace p2p
