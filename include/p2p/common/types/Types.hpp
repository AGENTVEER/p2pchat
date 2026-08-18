#pragma once

#include "p2p/common/utilities/Hex.hpp"
#include "p2p/common/time/Timestamp.hpp"
#include <array>
#include <vector>
#include <string>
#include <cstdint>
#include <compare>

namespace p2p::common {

// Fixed-size identifier definitions
template <size_t N>
struct ByteArray {
    std::array<uint8_t, N> data{};

    constexpr ByteArray() noexcept = default;
    constexpr explicit ByteArray(const std::array<uint8_t, N>& d) noexcept : data(d) {}
    
    explicit ByteArray(std::span<const uint8_t> span) {
        if (span.size() != N) {
            throw std::invalid_argument("Invalid span size for ByteArray");
        }
        std::copy_n(span.begin(), N, data.begin());
    }

    [[nodiscard]] std::string toHex() const {
        return Hex::encode(data);
    }

    [[nodiscard]] static ByteArray fromHex(std::string_view hex) {
        auto bytes = Hex::decode(hex);
        return ByteArray(bytes);
    }

    [[nodiscard]] constexpr const uint8_t* rawData() const noexcept { return data.data(); }
    [[nodiscard]] constexpr uint8_t* rawData() noexcept { return data.data(); }
    [[nodiscard]] constexpr size_t size() const noexcept { return N; }

    [[nodiscard]] constexpr bool operator==(const ByteArray& other) const noexcept = default;
    [[nodiscard]] constexpr auto operator<=>(const ByteArray& other) const noexcept = default;
};

using PeerId = ByteArray<20>;
using MessageId = ByteArray<16>;
using GroupId = ByteArray<16>;
using ConversationId = ByteArray<16>;
using TransferId = ByteArray<16>;
using SessionId = ByteArray<16>;
using PublicKey = ByteArray<32>;

// Enums directly mirroring ClassDiagram v7
enum class ConnectionState {
    Disconnected = 0,
    Discovering,
    Connecting,
    Handshaking,
    Connected,
    Closing,
    Failed
};

enum class ConnectionEvent {
    ConnectRequested = 0,
    IceEstablished,
    HandshakeComplete,
    SendFailed,
    CloseRequested,
    ErrorOccurred
};

enum class HandshakeRole {
    Initiator = 0,
    Responder
};

enum class DeliveryState {
    Pending = 0,
    Sending,
    Sent,
    Delivered,
    Read,
    Failed,
    Expired
};

enum class TransferStatus {
    Pending = 0,
    Active,
    Paused,
    Verifying,
    Complete,
    Failed,
    Aborted
};

enum class TransferEvent {
    Start = 0,
    Pause,
    Resume,
    ChunkComplete,
    AllChunksDone,
    Verified,
    VerifyFailed,
    Cancel,
    ErrorOccurred
};

enum class TransferDirection {
    Send = 0,
    Receive
};

enum class MessageType {
    Handshake = 1,
    Ping = 2,
    Pong = 3,
    Chat = 4,
    Group = 5,
    FileOffer = 6,
    FileChunk = 7,
    FileChunkAck = 8,
    Ack = 9,
    Typing = 10,
    Rekey = 11
};

enum class AckType {
    Delivered = 0,
    Read = 1
};

enum class GroupRole {
    Owner = 0,
    Member = 1
};

enum class CandidateType {
    Host = 0,
    ServerReflexive,
    PeerReflexive,
    Relayed
};

enum class ICERole {
    Controlling = 0,
    Controlled
};

enum class CandidatePairState {
    Frozen = 0,
    Waiting,
    InProgress,
    Succeeded,
    Failed
};

enum class ICEAgentState {
    New = 0,
    Gathering,
    Checking,
    Connected,
    Completed,
    Failed,
    Closed
};

enum class ICEEvent {
    StartGathering = 0,
    GatheringComplete,
    CheckingStarted,
    PairSucceeded,
    AllFailed,
    Close
};

enum class DHTMessageType {
    Ping = 0,
    Pong,
    FindNode,
    FindNodeResp,
    FindValue,
    FindValueResp,
    Store,
    StoreAck
};

enum class Transport {
    Tcp = 1,
    Udp = 2,
    Quic = 3
};

} // namespace p2p::common

// std::hash specializations for custom ByteArray keys in maps/sets
template <size_t N>
struct std::hash<p2p::common::ByteArray<N>> {
    size_t operator()(const p2p::common::ByteArray<N>& b) const noexcept {
        size_t h = 0xcbf29ce484222325ULL;
        for (size_t i = 0; i < N; ++i) {
            h ^= b.data[i];
            h *= 0x100000001b3ULL;
        }
        return h;
    }
};
