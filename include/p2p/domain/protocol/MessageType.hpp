#pragma once

// include/p2p/domain/protocol/MessageType.hpp

#include <cstdint>
#include <string_view>

namespace p2p {

enum class MessageType : std::uint8_t {
    HANDSHAKE       = 0,
    PING            = 1,
    PONG            = 2,
    CHAT            = 3,
    GROUP           = 4,
    FILE_OFFER      = 5,
    FILE_CHUNK      = 6,
    FILE_CHUNK_ACK  = 7,
    ACK             = 8,
    TYPING          = 9,
    REKEY           = 10,
};

[[nodiscard]] constexpr std::string_view toString(MessageType type) noexcept {
    switch (type) {
        case MessageType::HANDSHAKE:      return "HANDSHAKE";
        case MessageType::PING:           return "PING";
        case MessageType::PONG:           return "PONG";
        case MessageType::CHAT:           return "CHAT";
        case MessageType::GROUP:          return "GROUP";
        case MessageType::FILE_OFFER:     return "FILE_OFFER";
        case MessageType::FILE_CHUNK:     return "FILE_CHUNK";
        case MessageType::FILE_CHUNK_ACK: return "FILE_CHUNK_ACK";
        case MessageType::ACK:            return "ACK";
        case MessageType::TYPING:         return "TYPING";
        case MessageType::REKEY:          return "REKEY";
        default:                          return "UNKNOWN";
    }
}

}  // namespace p2p
