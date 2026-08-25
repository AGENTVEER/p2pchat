// src/p2p/infrastructure/protocol/handlers/FileMessageHandler.cpp

#include "p2p/infrastructure/protocol/handlers/FileMessageHandler.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

#include "file_transfer.pb.h"

namespace p2p {

Result<void> FileMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (!receiver_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No file transfer receiver configured"));
    }

    if (frame.header.type == MessageType::FILE_OFFER) {
        auto offerRes = ProtoConverter::deserializeFileOffer(frame.payload);
        if (!offerRes.has_value()) return std::unexpected(offerRes.error());
        return receiver_->handleOffer(sender, *offerRes);
    } else if (frame.header.type == MessageType::FILE_CHUNK) {
        auto chunkRes = ProtoConverter::deserializeFileChunk(frame.payload);
        if (!chunkRes.has_value()) return std::unexpected(chunkRes.error());
        return receiver_->handleChunk(sender, *chunkRes);
    }

    return {};
}

Result<void> FileAckMessageHandler::handle(const PeerId& sender, const Frame& frame) {
    if (!receiver_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No file transfer receiver configured"));
    }

    proto::FileChunkAckProto ack;
    if (ack.ParseFromArray(frame.payload.data(), static_cast<int>(frame.payload.size()))) {
        if (ack.transfer_id().size() == 16) {
            TransferId tId;
            std::copy_n(reinterpret_cast<const std::byte*>(ack.transfer_id().data()), 16, tId.value.begin());
            receiver_->handleAck(sender, tId, ack.index());
        }
    }
    return {};
}

}  // namespace p2p
