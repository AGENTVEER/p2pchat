// src/p2p/domain/connection/ConnectionStateMachine.cpp

#include "p2p/domain/connection/ConnectionStateMachine.hpp"
#include "p2p/common/Error.hpp"

#include <optional>
#include <sstream>

namespace p2p {

namespace {

// ── Transition Table ──────────────────────────────────────────────────────────
// Encodes all valid (state, event) → next_state mappings.
// Any combination not listed here is INVALID.

struct TransitionEntry {
    ConnectionState from;
    ConnectionEvent event;
    ConnectionState to;
};

constexpr TransitionEntry TRANSITIONS[] = {
    // DISCONNECTED transitions
    {ConnectionState::DISCONNECTED, ConnectionEvent::CONNECT_REQUESTED, ConnectionState::DISCOVERING},

    // DISCOVERING transitions
    {ConnectionState::DISCOVERING,  ConnectionEvent::ICE_ESTABLISHED,    ConnectionState::CONNECTING},
    {ConnectionState::DISCOVERING,  ConnectionEvent::CONNECT_REQUESTED,  ConnectionState::CONNECTING},  // direct TCP fallback
    {ConnectionState::DISCOVERING,  ConnectionEvent::ERROR,              ConnectionState::FAILED},

    // CONNECTING transitions
    {ConnectionState::CONNECTING,   ConnectionEvent::HANDSHAKE_COMPLETE, ConnectionState::CONNECTED},
    {ConnectionState::CONNECTING,   ConnectionEvent::ERROR,              ConnectionState::FAILED},

    // CONNECTED transitions
    {ConnectionState::CONNECTED,    ConnectionEvent::CLOSE_REQUESTED,    ConnectionState::CLOSING},
    {ConnectionState::CONNECTED,    ConnectionEvent::SEND_FAILED,        ConnectionState::FAILED},
    {ConnectionState::CONNECTED,    ConnectionEvent::ERROR,              ConnectionState::FAILED},

    // CLOSING transitions
    {ConnectionState::CLOSING,      ConnectionEvent::ERROR,              ConnectionState::FAILED},

    // FAILED and CLOSING are terminal — no outgoing transitions
};

}  // namespace

ConnectionStateMachine::ConnectionStateMachine() noexcept
    : current_{ConnectionState::DISCONNECTED} {}

std::optional<ConnectionState> ConnectionStateMachine::nextState(
    ConnectionState current, ConnectionEvent event) noexcept {
    for (const auto& t : TRANSITIONS) {
        if (t.from == current && t.event == event) {
            return t.to;
        }
    }
    return std::nullopt;
}

Result<void> ConnectionStateMachine::transition(ConnectionEvent event) noexcept {
    auto next = nextState(current_, event);
    if (!next.has_value()) {
        return std::unexpected(Error::make(
            ErrorCode::InvalidState,
            std::string{"Invalid connection transition: "} +
            std::string{toString(current_)} + " + " +
            std::string{toString(event)}
        ));
    }
    current_ = *next;
    return {};
}

std::vector<ConnectionEvent> ConnectionStateMachine::validTransitions() const noexcept {
    std::vector<ConnectionEvent> result;
    for (const auto& t : TRANSITIONS) {
        if (t.from == current_) {
            result.push_back(t.event);
        }
    }
    return result;
}

}  // namespace p2p
