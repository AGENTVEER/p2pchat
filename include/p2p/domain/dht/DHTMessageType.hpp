#pragma once

// include/p2p/domain/dht/DHTMessageType.hpp

#include <cstdint>
#include <string_view>

namespace p2p {

enum class DHTMessageType : std::uint8_t {
    PING            = 0,
    PONG            = 1,
    FIND_NODE       = 2,
    FIND_NODE_RESP  = 3,
    FIND_VALUE      = 4,
    FIND_VALUE_RESP = 5,
    STORE           = 6,
    STORE_ACK       = 7,
};

[[nodiscard]] constexpr std::string_view toString(DHTMessageType t) noexcept {
    switch (t) {
        case DHTMessageType::PING:            return "PING";
        case DHTMessageType::PONG:            return "PONG";
        case DHTMessageType::FIND_NODE:       return "FIND_NODE";
        case DHTMessageType::FIND_NODE_RESP:  return "FIND_NODE_RESP";
        case DHTMessageType::FIND_VALUE:      return "FIND_VALUE";
        case DHTMessageType::FIND_VALUE_RESP: return "FIND_VALUE_RESP";
        case DHTMessageType::STORE:           return "STORE";
        case DHTMessageType::STORE_ACK:       return "STORE_ACK";
        default:                              return "UNKNOWN";
    }
}

}  // namespace p2p
