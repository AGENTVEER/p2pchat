// tests/unit/test_value_objects.cpp

#include <gtest/gtest.h>
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/Uuid.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"

namespace p2p::tests {

TEST(PeerId, DefaultIsZero) {
    PeerId id{};
    for (auto b : id.value) {
        EXPECT_EQ(b, std::byte{0});
    }
}

TEST(PeerId, HexRoundTrip) {
    std::array<std::byte, 20> raw{};
    raw[0] = std::byte{0xAB};
    raw[19] = std::byte{0xCD};
    PeerId id{raw};
    auto hex = id.toHex();
    ASSERT_EQ(hex.size(), 40u);
    EXPECT_EQ(hex.substr(0, 2), "ab");
    EXPECT_EQ(hex.substr(38, 2), "cd");
}

TEST(PeerId, XorDistanceSymmetric) {
    PeerId a{}, b{};
    a.value[0] = std::byte{0x01};
    b.value[0] = std::byte{0x02};
    EXPECT_EQ(a.xorDistance(b), b.xorDistance(a));
}

TEST(PeerId, EqualityAndLessThan) {
    PeerId a{}, b{};
    EXPECT_EQ(a, b);
    a.value[0] = std::byte{1};
    EXPECT_NE(a, b);
    EXPECT_TRUE(b < a);
}

TEST(MessageId, GenerateUnique) {
    auto id1 = MessageId::generate();
    auto id2 = MessageId::generate();
    EXPECT_NE(id1, id2);
}

TEST(GroupId, GenerateUnique) {
    auto g1 = GroupId::generate();
    auto g2 = GroupId::generate();
    EXPECT_NE(g1, g2);
}

TEST(Uuid, GenerateAndHex) {
    auto u = Uuid::generate();
    EXPECT_EQ(u.toHex().size(), 32u);
}

TEST(Timestamp, NowIsPositive) {
    auto t = Timestamp::now();
    EXPECT_GT(t.epochMs, 0LL);
}

TEST(Timestamp, Ordering) {
    auto t1 = Timestamp::now();
    auto t2 = Timestamp{t1.epochMs + 1};
    EXPECT_LT(t1.epochMs, t2.epochMs);
}

}  // namespace p2p::tests
