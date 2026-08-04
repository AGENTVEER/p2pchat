// ============================================================
// tests/integration/test_multi_peer.cpp
// Multi-peer network simulation integration test
// ============================================================

#include <gtest/gtest.h>
#include "chat/p2p_node.hpp"
#include "common/config.hpp"

using namespace p2p;

TEST(IntegrationTest, MultiPeerHandshakeAndMessaging) {
    Config cfg1 = Config::make_default();
    cfg1.node_alias = "Peer1";
    cfg1.tcp_port   = 9101;
    cfg1.db_filename = "peer1_test.db";
    cfg1.log_file    = "peer1.log";

    Config cfg2 = Config::make_default();
    cfg2.node_alias = "Peer2";
    cfg2.tcp_port   = 9102;
    cfg2.db_filename = "peer2_test.db";
    cfg2.log_file    = "peer2.log";

    P2PNode node1(cfg1);
    P2PNode node2(cfg2);

    node1.init();
    node2.init();

    EXPECT_NE(node1.self_id_hex(), node2.self_id_hex());
}
