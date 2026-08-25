// tests/unit/test_connection_state_machine.cpp

#include <gtest/gtest.h>
#include "p2p/domain/connection/ConnectionStateMachine.hpp"

namespace p2p::tests {

TEST(ConnectionStateMachine, InitialStateIsDisconnected) {
    ConnectionStateMachine sm;
    EXPECT_EQ(sm.state(), ConnectionState::DISCONNECTED);
}

TEST(ConnectionStateMachine, HappyPathConnectFlow) {
    ConnectionStateMachine sm;
    EXPECT_TRUE(sm.transition(ConnectionEvent::CONNECT_REQUESTED).has_value());
    EXPECT_EQ(sm.state(), ConnectionState::CONNECTING);

    EXPECT_TRUE(sm.transition(ConnectionEvent::HANDSHAKE_COMPLETE).has_value());
    EXPECT_EQ(sm.state(), ConnectionState::CONNECTED);
}

TEST(ConnectionStateMachine, CanSendOnlyWhenConnected) {
    ConnectionStateMachine sm;
    EXPECT_FALSE(sm.canSend());

    (void)sm.transition(ConnectionEvent::CONNECT_REQUESTED);
    EXPECT_FALSE(sm.canSend());

    (void)sm.transition(ConnectionEvent::HANDSHAKE_COMPLETE);
    EXPECT_TRUE(sm.canSend());
}

TEST(ConnectionStateMachine, DisconnectFromConnected) {
    ConnectionStateMachine sm;
    (void)sm.transition(ConnectionEvent::CONNECT_REQUESTED);
    (void)sm.transition(ConnectionEvent::HANDSHAKE_COMPLETE);
    (void)sm.transition(ConnectionEvent::CLOSE_REQUESTED);
    EXPECT_EQ(sm.state(), ConnectionState::DISCONNECTED);
}

TEST(ConnectionStateMachine, ErrorFromConnected) {
    ConnectionStateMachine sm;
    (void)sm.transition(ConnectionEvent::CONNECT_REQUESTED);
    (void)sm.transition(ConnectionEvent::HANDSHAKE_COMPLETE);
    (void)sm.transition(ConnectionEvent::ERROR);
    EXPECT_EQ(sm.state(), ConnectionState::RECONNECTING);
}

TEST(ConnectionStateMachine, InvalidTransitionReturnsError) {
    ConnectionStateMachine sm;
    // Cannot do HANDSHAKE_COMPLETE from DISCONNECTED
    auto res = sm.transition(ConnectionEvent::HANDSHAKE_COMPLETE);
    EXPECT_FALSE(res.has_value());
}

}  // namespace p2p::tests
