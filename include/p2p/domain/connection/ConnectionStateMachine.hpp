#pragma once

// include/p2p/domain/connection/ConnectionStateMachine.hpp
// Deterministic state machine for a single peer connection.
//
// Valid transitions:
//
//   DISCONNECTED  --CONNECT_REQUESTED-->  DISCOVERING
//   DISCONNECTED  --CONNECT_REQUESTED-->  CONNECTING   (direct TCP, no ICE)
//   DISCOVERING   --ICE_ESTABLISHED--->  CONNECTING
//   CONNECTING    --HANDSHAKE_COMPLETE-> CONNECTED
//   CONNECTED     --CLOSE_REQUESTED-->   CLOSING
//   CONNECTED     --SEND_FAILED------->  FAILED
//   CONNECTED     --ERROR------------->  FAILED
//   CLOSING       --ERROR------------->  FAILED
//   ANY           --ERROR------------->  FAILED
//
// FAILED and CLOSING are terminal states.

#include "p2p/domain/connection/ConnectionState.hpp"
#include "p2p/common/Result.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace p2p {

/// Thread safety:
/// NOT thread-safe. Must be accessed from a single strand or under external lock.
class ConnectionStateMachine {
public:
    ConnectionStateMachine() noexcept;

    /// Attempt a state transition. Returns Error if the event is invalid
    /// in the current state.
    [[nodiscard]] Result<void> transition(ConnectionEvent event) noexcept;

    /// Current state.
    [[nodiscard]] ConnectionState state() const noexcept { return current_; }

    /// True if in CONNECTED state (can send frames).
    [[nodiscard]] bool canSend() const noexcept {
        return current_ == ConnectionState::CONNECTED;
    }

    /// True if the state machine has reached a terminal state (FAILED or CLOSING).
    [[nodiscard]] bool isTerminal() const noexcept {
        return current_ == ConnectionState::FAILED ||
               current_ == ConnectionState::CLOSING;
    }

    /// Returns the list of valid events in the current state.
    [[nodiscard]] std::vector<ConnectionEvent> validTransitions() const noexcept;

private:
    ConnectionState current_{ConnectionState::DISCONNECTED};

    /// Returns the next state for (current, event), or nullopt if invalid.
    [[nodiscard]] static std::optional<ConnectionState> nextState(
        ConnectionState current, ConnectionEvent event) noexcept;
};

}  // namespace p2p
