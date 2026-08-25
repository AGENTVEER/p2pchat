// tests/unit/test_delivery_tracker.cpp

#include <gtest/gtest.h>
#include "p2p/application/delivery/DeliveryTracker.hpp"

namespace p2p::tests {

static p2p::PeerId makePeer(std::uint8_t id) {
    p2p::PeerId p{};
    p.value[0] = std::byte{id};
    return p;
}

TEST(DeliveryTracker, TrackAndAck) {
    DeliveryTracker tracker;
    auto msgId = MessageId::generate();

    std::array<PeerId, 2> targets{makePeer(1), makePeer(2)};
    tracker.track(msgId, targets);

    tracker.ack(msgId, makePeer(1), AckType::DELIVERED);

    auto rec = tracker.getRecord(msgId);
    ASSERT_TRUE(rec.has_value());

    auto state1 = rec->stateFor(makePeer(1));
    ASSERT_TRUE(state1.has_value());
    EXPECT_EQ(*state1, DeliveryState::DELIVERED);

    auto state2 = rec->stateFor(makePeer(2));
    ASSERT_TRUE(state2.has_value());
    EXPECT_NE(*state2, DeliveryState::DELIVERED);
}

TEST(DeliveryTracker, ReadAckUpgradesFromDelivered) {
    DeliveryTracker tracker;
    auto msgId = MessageId::generate();
    std::array<PeerId, 1> targets{makePeer(1)};
    tracker.track(msgId, targets);

    tracker.ack(msgId, makePeer(1), AckType::DELIVERED);
    tracker.ack(msgId, makePeer(1), AckType::READ);

    auto rec = tracker.getRecord(msgId);
    ASSERT_TRUE(rec.has_value());
    auto state = rec->stateFor(makePeer(1));
    ASSERT_TRUE(state.has_value());
    EXPECT_EQ(*state, DeliveryState::READ);
}

TEST(DeliveryTracker, UnknownMsgIdReturnsError) {
    DeliveryTracker tracker;
    auto msgId = MessageId::generate();
    auto rec = tracker.getRecord(msgId);
    EXPECT_FALSE(rec.has_value());
}

TEST(DeliveryTracker, TimeoutMarksExpired) {
    DeliveryTracker tracker;
    auto msgId = MessageId::generate();
    std::array<PeerId, 1> targets{makePeer(5)};
    tracker.track(msgId, targets);

    tracker.timeout(msgId, makePeer(5));

    auto rec = tracker.getRecord(msgId);
    ASSERT_TRUE(rec.has_value());
    auto state = rec->stateFor(makePeer(5));
    ASSERT_TRUE(state.has_value());
    EXPECT_EQ(*state, DeliveryState::EXPIRED);
}

}  // namespace p2p::tests
