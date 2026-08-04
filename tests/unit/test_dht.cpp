// ============================================================
// tests/unit/test_dht.cpp
// GoogleTest suite for Kademlia DHT algorithms
// ============================================================

#include <gtest/gtest.h>
#include "dht/kbucket.hpp"
#include "dht/routing_table.hpp"
#include "common/types.hpp"

using namespace p2p;
using namespace p2p::dht;

TEST(DHTTest, NodeIdDistanceXOR) {
    NodeId id1 = NodeId::from_hex("0000000000000000000000000000000000000001");
    NodeId id2 = NodeId::from_hex("0000000000000000000000000000000000000003");

    NodeId dist = id1 ^ id2;
    EXPECT_EQ(dist.to_hex(), "0000000000000000000000000000000000000002");
    EXPECT_EQ(dist.leading_zeros(), 158);
}

TEST(DHTTest, KBucketAddAndFind) {
    KBucket bucket(5);
    NodeInfo n1;
    n1.id = NodeId::random();
    n1.endpoint = {"127.0.0.1", 9000};

    EXPECT_TRUE(bucket.add(n1));
    EXPECT_EQ(bucket.size(), 1u);

    auto found = bucket.find(n1.id);
    ASSERT_TRUE(found.has_value());
    EXPECT_EQ(found->endpoint.port, 9000);
}

TEST(DHTTest, RoutingTableFindClosest) {
    NodeId self = NodeId::random();
    RoutingTable table(self, 20);

    for (int i = 0; i < 30; ++i) {
        NodeInfo n;
        n.id = NodeId::random();
        n.endpoint = {"127.0.0.1", static_cast<uint16_t>(9000 + i)};
        table.add_node(n);
    }

    NodeId target = NodeId::random();
    auto closest = table.find_closest(target, 10);
    EXPECT_LE(closest.size(), 10u);
}
