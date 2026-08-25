// tests/unit/test_routing_table.cpp

#include <gtest/gtest.h>
#include "p2p/application/dht/RoutingTable.hpp"
#include "p2p/application/dht/LruEvictionPolicy.hpp"

namespace p2p::tests {

static p2p::PeerId makePeerId(std::uint8_t first) {
    std::array<std::byte, 20> raw{};
    raw[0] = std::byte{first};
    return p2p::PeerId{raw};
}

TEST(RoutingTable, AddAndFindClosest) {
    auto evict = std::make_shared<p2p::LruEvictionPolicy>();
    p2p::RoutingTable rt{makePeerId(0x00), evict};

    p2p::Contact c1{makePeerId(0x01), {}, p2p::Timestamp::now()};
    p2p::Contact c2{makePeerId(0x02), {}, p2p::Timestamp::now()};
    p2p::Contact c3{makePeerId(0x03), {}, p2p::Timestamp::now()};

    EXPECT_TRUE(rt.addContact(c1));
    EXPECT_TRUE(rt.addContact(c2));
    EXPECT_TRUE(rt.addContact(c3));

    EXPECT_EQ(rt.totalContacts(), 3u);

    auto closest = rt.findClosest(makePeerId(0x01), 2);
    ASSERT_FALSE(closest.empty());
    EXPECT_EQ(closest.front().nodeId, makePeerId(0x01));
}

TEST(RoutingTable, DoesNotAddSelf) {
    p2p::RoutingTable rt{makePeerId(0xAB)};
    p2p::Contact self{makePeerId(0xAB), {}, p2p::Timestamp::now()};
    EXPECT_FALSE(rt.addContact(self));
    EXPECT_EQ(rt.totalContacts(), 0u);
}

TEST(RoutingTable, RemoveContact) {
    p2p::RoutingTable rt{makePeerId(0x00)};
    p2p::Contact c{makePeerId(0x05), {}, p2p::Timestamp::now()};
    rt.addContact(c);
    EXPECT_EQ(rt.totalContacts(), 1u);
    rt.removeContact(makePeerId(0x05));
    EXPECT_EQ(rt.totalContacts(), 0u);
}

TEST(RoutingTable, FindClosestReturnsAtMostK) {
    p2p::RoutingTable rt{makePeerId(0x00)};
    for (std::uint8_t i = 1; i <= 30; ++i) {
        rt.addContact(p2p::Contact{makePeerId(i), {}, p2p::Timestamp::now()});
    }
    auto closest = rt.findClosest(makePeerId(0x10), 20);
    EXPECT_LE(closest.size(), 20u);
}

}  // namespace p2p::tests
