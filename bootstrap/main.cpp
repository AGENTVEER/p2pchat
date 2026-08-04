// ============================================================
// bootstrap/main.cpp
// Dedicated Bootstrap Node binary for P2P network join
// ============================================================

#include <iostream>
#include <string>
#include <csignal>

#include <boost/asio/io_context.hpp>
#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "common/config.hpp"
#include "common/logger.hpp"
#include "crypto/crypto_manager.hpp"
#include "transport/connection_manager.hpp"
#include "dht/dht_node.hpp"

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;

int main(int argc, char* argv[]) {
    uint16_t port = 9000;
    if (argc > 1) {
        port = static_cast<uint16_t>(std::stoi(argv[1]));
    }

    p2p::log::init("bootstrap.log");
    auto logger = p2p::log::get("Bootstrap");

    logger->info("==========================================");
    logger->info(" Starting Decentralized Bootstrap Node");
    logger->info(" Port: {}", port);
    logger->info("==========================================");

    p2p::Config cfg = p2p::Config::make_default();
    cfg.tcp_port = port;

    p2p::crypto::CryptoManager crypto;
    auto identity = crypto.generate_identity();
    auto self_id  = crypto.node_id_from_pubkey(identity.pub);

    logger->info("Bootstrap Node ID: {}", self_id.to_hex());

    asio::io_context ioc;
    p2p::transport::ConnectionManager conns(ioc, crypto, cfg, logger);
    p2p::dht::DhtNode dht(ioc, self_id, conns, cfg, logger);

    asio::co_spawn(ioc, [&]() -> awaitable<void> {
        co_await conns.start_accept(port);
    }, asio::detached);

    asio::co_spawn(ioc, [&]() -> awaitable<void> {
        co_await dht.start();
    }, asio::detached);

    logger->info("Bootstrap Node running. Press Ctrl+C to stop.");
    ioc.run();

    return 0;
}
