// src/p2p/infrastructure/serialization/ProtoConverter.cpp

#include "p2p/infrastructure/serialization/ProtoConverter.hpp"
#include "p2p/common/Error.hpp"

#include "common.pb.h"
#include "identity.pb.h"
#include "messaging.pb.h"
#include "file_transfer.pb.h"
#include "dht.pb.h"

namespace p2p {

namespace {

std::vector<std::byte> toByteVector(const std::string& str) {
    const auto* p = reinterpret_cast<const std::byte*>(str.data());
    return {p, p + str.size()};
}

std::string toString(std::span<const std::byte> bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

}  // namespace

Result<std::vector<std::byte>> ProtoConverter::serializeEnvelope(const MessageEnvelope& env) {
    proto::MessageEnvelopeProto proto;
    proto.set_message_id(env.messageId.value.data(), env.messageId.value.size());
    proto.mutable_sender()->set_value(env.sender.value.data(), env.sender.value.size());
    proto.set_conversation_id(env.conversationId.value.data(), env.conversationId.value.size());
    proto.set_type(static_cast<std::uint32_t>(env.type));
    proto.mutable_timestamp()->set_epoch_ms(env.timestamp.epochMs);
    proto.set_payload(env.payload.data(), env.payload.size());

    std::string out;
    if (!proto.SerializeToString(&out)) {
        return std::unexpected(Error::make(ErrorCode::SerializationFailure, "Failed to serialize MessageEnvelope"));
    }
    return toByteVector(out);
}

Result<MessageEnvelope> ProtoConverter::deserializeEnvelope(std::span<const std::byte> data) {
    proto::MessageEnvelopeProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse MessageEnvelope proto"));
    }

    if (proto.message_id().size() != 16 || proto.sender().value().size() != 20 || proto.conversation_id().size() != 16) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid field lengths in MessageEnvelope proto"));
    }

    MessageEnvelope env;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.message_id().data()), 16, env.messageId.value.begin());
    std::copy_n(reinterpret_cast<const std::byte*>(proto.sender().value().data()), 20, env.sender.value.begin());
    std::copy_n(reinterpret_cast<const std::byte*>(proto.conversation_id().data()), 16, env.conversationId.value.begin());
    env.type = static_cast<MessageType>(proto.type());
    env.timestamp = Timestamp{proto.timestamp().epoch_ms()};
    env.payload = toByteVector(proto.payload());

    return env;
}

Result<std::vector<std::byte>> ProtoConverter::serializeMessage(const Message& msg) {
    proto::MessageProto proto;
    proto.set_message_id(msg.messageId.value.data(), msg.messageId.value.size());
    proto.set_conversation_id(msg.conversationId.value.data(), msg.conversationId.value.size());
    proto.mutable_sender()->set_value(msg.sender.value.data(), msg.sender.value.size());
    proto.mutable_content()->set_text(msg.content.text);
    proto.mutable_timestamp()->set_epoch_ms(msg.timestamp.epochMs);

    std::string out;
    if (!proto.SerializeToString(&out)) {
        return std::unexpected(Error::make(ErrorCode::SerializationFailure, "Failed to serialize Message"));
    }
    return toByteVector(out);
}

Result<Message> ProtoConverter::deserializeMessage(std::span<const std::byte> data) {
    proto::MessageProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse Message proto"));
    }

    if (proto.message_id().size() != 16 || proto.sender().value().size() != 20 || proto.conversation_id().size() != 16) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid field lengths in Message proto"));
    }

    Message msg;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.message_id().data()), 16, msg.messageId.value.begin());
    std::copy_n(reinterpret_cast<const std::byte*>(proto.conversation_id().data()), 16, msg.conversationId.value.begin());
    std::copy_n(reinterpret_cast<const std::byte*>(proto.sender().value().data()), 20, msg.sender.value.begin());
    msg.content.text = proto.content().text();
    msg.timestamp = Timestamp{proto.timestamp().epoch_ms()};

    return msg;
}

Result<std::vector<std::byte>> ProtoConverter::serializeFileOffer(const FileOffer& offer) {
    proto::FileOfferProto proto;
    proto.set_transfer_id(offer.transferId.value.data(), offer.transferId.value.size());
    proto.set_file_name(offer.fileName);
    proto.set_file_size(offer.fileSize);
    proto.set_total_chunks(offer.totalChunks);
    proto.set_sha256(offer.sha256);

    std::string out;
    if (!proto.SerializeToString(&out)) {
        return std::unexpected(Error::make(ErrorCode::SerializationFailure, "Failed to serialize FileOffer"));
    }
    return toByteVector(out);
}

Result<FileOffer> ProtoConverter::deserializeFileOffer(std::span<const std::byte> data) {
    proto::FileOfferProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse FileOffer proto"));
    }

    if (proto.transfer_id().size() != 16) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid transfer ID length in FileOffer"));
    }

    FileOffer offer;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.transfer_id().data()), 16, offer.transferId.value.begin());
    offer.fileName = proto.file_name();
    offer.fileSize = proto.file_size();
    offer.totalChunks = proto.total_chunks();
    offer.sha256 = proto.sha256();

    return offer;
}

Result<std::vector<std::byte>> ProtoConverter::serializeFileChunk(const FileChunk& chunk) {
    proto::FileChunkProto proto;
    proto.set_transfer_id(chunk.transferId.value.data(), chunk.transferId.value.size());
    proto.set_index(chunk.index);
    proto.set_data(chunk.data.data(), chunk.data.size());
    proto.set_sha256(chunk.sha256);

    std::string out;
    if (!proto.SerializeToString(&out)) {
        return std::unexpected(Error::make(ErrorCode::SerializationFailure, "Failed to serialize FileChunk"));
    }
    return toByteVector(out);
}

Result<FileChunk> ProtoConverter::deserializeFileChunk(std::span<const std::byte> data) {
    proto::FileChunkProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse FileChunk proto"));
    }

    if (proto.transfer_id().size() != 16) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid transfer ID in FileChunk"));
    }

    FileChunk chunk;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.transfer_id().data()), 16, chunk.transferId.value.begin());
    chunk.index = proto.index();
    chunk.data = toByteVector(proto.data());
    chunk.sha256 = proto.sha256();

    return chunk;
}

Result<std::vector<std::byte>> ProtoConverter::serializePeerRecord(const PeerRecord& record) {
    proto::PeerRecordProto proto;
    proto.mutable_peer_id()->set_value(record.peerId.value.data(), record.peerId.value.size());
    proto.mutable_public_key()->set_value(record.publicKey.value.data(), record.publicKey.value.size());
    proto.set_alias(record.alias);
    proto.mutable_last_seen()->set_epoch_ms(record.lastSeen.epochMs);
    proto.set_fail_count(record.failCount);

    for (const auto& ep : record.endpoints) {
        auto* epProto = proto.add_endpoints();
        epProto->set_address(ep.address);
        epProto->set_port(ep.port);
        epProto->set_transport(ep.transport == Transport::TCP ? "TCP" : (ep.transport == Transport::UDP ? "UDP" : "QUIC"));
    }

    std::string out;
    if (!proto.SerializeToString(&out)) {
        return std::unexpected(Error::make(ErrorCode::SerializationFailure, "Failed to serialize PeerRecord"));
    }
    return toByteVector(out);
}

Result<PeerRecord> ProtoConverter::deserializePeerRecord(std::span<const std::byte> data) {
    proto::PeerRecordProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse PeerRecord proto"));
    }

    if (proto.peer_id().value().size() != 20 || proto.public_key().value().size() != 32) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid field lengths in PeerRecord proto"));
    }

    PeerRecord record;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.peer_id().value().data()), 20, record.peerId.value.begin());
    std::copy_n(reinterpret_cast<const std::byte*>(proto.public_key().value().data()), 32, record.publicKey.value.begin());
    record.alias = proto.alias();
    record.lastSeen = Timestamp{proto.last_seen().epoch_ms()};
    record.failCount = proto.fail_count();

    for (int i = 0; i < proto.endpoints_size(); ++i) {
        const auto& epProto = proto.endpoints(i);
        Transport t = Transport::TCP;
        if (epProto.transport() == "UDP") t = Transport::UDP;
        else if (epProto.transport() == "QUIC") t = Transport::QUIC;
        record.endpoints.emplace_back(epProto.address(), static_cast<std::uint16_t>(epProto.port()), t);
    }

    return record;
}

Result<std::vector<std::byte>> ProtoConverter::serializeDHTRecord(const DHTRecord& record) {
    proto::DHTRecordProto proto;
    proto.mutable_key()->set_value(record.key.value.data(), record.key.value.size());
    proto.set_payload(record.payload.data(), record.payload.size());
    proto.mutable_stored_at()->set_epoch_ms(record.storedAt.epochMs);
    proto.mutable_expires_at()->set_epoch_ms(record.expiresAt.epochMs);
    proto.set_publisher_signature(record.publisherSignature.data(), record.publisherSignature.size());

    std::string out;
    if (!proto.SerializeToString(&out)) {
        return std::unexpected(Error::make(ErrorCode::SerializationFailure, "Failed to serialize DHTRecord"));
    }
    return toByteVector(out);
}

Result<DHTRecord> ProtoConverter::deserializeDHTRecord(std::span<const std::byte> data) {
    proto::DHTRecordProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Failed to parse DHTRecord proto"));
    }

    if (proto.key().value().size() != 20) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "Invalid key length in DHTRecord"));
    }

    DHTRecord record;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.key().value().data()), 20, record.key.value.begin());
    record.payload = toByteVector(proto.payload());
    record.storedAt = Timestamp{proto.stored_at().epoch_ms()};
    record.expiresAt = Timestamp{proto.expires_at().epoch_ms()};
    record.publisherSignature = toByteVector(proto.publisher_signature());

    return record;
}

}  // namespace p2p
