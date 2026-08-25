#pragma once

// src/p2p/infrastructure/serialization/ProtoConverter.hpp
// Explicit translation boundaries between Domain entities and Protobuf DTOs.
// Domain objects never directly include or depend on protobuf types.

#include "p2p/common/Result.hpp"
#include "p2p/domain/dht/Contact.hpp"
#include "p2p/domain/dht/DHTRecord.hpp"
#include "p2p/domain/file_transfer/FileChunk.hpp"
#include "p2p/domain/file_transfer/FileOffer.hpp"
#include "p2p/domain/identity/NodeIdentity.hpp"
#include "p2p/domain/messaging/Message.hpp"
#include "p2p/domain/messaging/MessageEnvelope.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"
#include "p2p/domain/peer/PeerRecord.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace p2p {

class ProtoConverter {
public:
    // ── Message Envelope ──────────────────────────────────────────────────────
    [[nodiscard]] static Result<std::vector<std::byte>> serializeEnvelope(const MessageEnvelope& envelope);
    [[nodiscard]] static Result<MessageEnvelope>        deserializeEnvelope(std::span<const std::byte> data);

    // ── Message ───────────────────────────────────────────────────────────────
    [[nodiscard]] static Result<std::vector<std::byte>> serializeMessage(const Message& message);
    [[nodiscard]] static Result<Message>                deserializeMessage(std::span<const std::byte> data);

    // ── File Offer / Chunk ────────────────────────────────────────────────────
    [[nodiscard]] static Result<std::vector<std::byte>> serializeFileOffer(const FileOffer& offer);
    [[nodiscard]] static Result<FileOffer>              deserializeFileOffer(std::span<const std::byte> data);

    [[nodiscard]] static Result<std::vector<std::byte>> serializeFileChunk(const FileChunk& chunk);
    [[nodiscard]] static Result<FileChunk>              deserializeFileChunk(std::span<const std::byte> data);

    // ── Peer Record ───────────────────────────────────────────────────────────
    [[nodiscard]] static Result<std::vector<std::byte>> serializePeerRecord(const PeerRecord& record);
    [[nodiscard]] static Result<PeerRecord>              deserializePeerRecord(std::span<const std::byte> data);

    // ── DHT Record ────────────────────────────────────────────────────────────
    [[nodiscard]] static Result<std::vector<std::byte>> serializeDHTRecord(const DHTRecord& record);
    [[nodiscard]] static Result<DHTRecord>              deserializeDHTRecord(std::span<const std::byte> data);
};

}  // namespace p2p
