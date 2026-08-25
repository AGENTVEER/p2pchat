#pragma once

// include/p2p/domain/connection/ConnectionState.hpp
// Enumerations for the connection state machine.

#include <cstdint>
#include <string_view>

namespace p2p {

/// States of a single peer connection.
enum class ConnectionState : std::uint8_t {
    DISCONNECTED = 0,  ///< No connection exists
    DISCOVERING  = 1,  ///< ICE candidate gathering / NAT traversal in progress
    CONNECTING   = 2,  ///< TCP/UDP socket connecting
    HANDSHAKING  = 3,  ///< Cryptographic handshake in progress
    CONNECTED    = 4,  ///< Fully established, can send/receive frames
    CLOSING      = 5,  ///< Graceful close in progress
    FAILED       = 6,  ///< Unrecoverable error; terminal state
};

/// Events that drive connection state transitions.
enum class ConnectionEvent : std::uint8_t {
    CONNECT_REQUESTED  = 0,
    ICE_ESTABLISHED    = 1,
    HANDSHAKE_COMPLETE = 2,
    SEND_FAILED        = 3,
    CLOSE_REQUESTED    = 4,
    ERROR              = 5,
};

[[nodiscard]] constexpr std::string_view toString(ConnectionState s) noexcept {
    switch (s) {
        case ConnectionState::DISCONNECTED: return "DISCONNECTED";
        case ConnectionState::DISCOVERING:  return "DISCOVERING";
        case ConnectionState::CONNECTING:   return "CONNECTING";
        case ConnectionState::HANDSHAKING:  return "HANDSHAKING";
        case ConnectionState::CONNECTED:    return "CONNECTED";
        case ConnectionState::CLOSING:      return "CLOSING";
        case ConnectionState::FAILED:       return "FAILED";
        default:                            return "UNKNOWN";
    }
}

[[nodiscard]] constexpr std::string_view toString(ConnectionEvent e) noexcept {
    switch (e) {
        case ConnectionEvent::CONNECT_REQUESTED:  return "CONNECT_REQUESTED";
        case ConnectionEvent::ICE_ESTABLISHED:    return "ICE_ESTABLISHED";
        case ConnectionEvent::HANDSHAKE_COMPLETE: return "HANDSHAKE_COMPLETE";
        case ConnectionEvent::SEND_FAILED:        return "SEND_FAILED";
        case ConnectionEvent::CLOSE_REQUESTED:    return "CLOSE_REQUESTED";
        case ConnectionEvent::ERROR:              return "ERROR";
        default:                                  return "UNKNOWN";
    }
}

}  // namespace p2p
