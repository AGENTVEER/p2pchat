#include "p2p/runtime/NodeAPI.hpp"
#include "p2p/logging/Logger.hpp"
#include <iostream>
#include <string>
#include <sstream>

int main(int argc, char* argv[]) {
    p2p::logging::Logger::init("p2p_node");
    LOG_INFO("=================================================");
    LOG_INFO("       P2P Encrypted Chat Application (C++23)     ");
    LOG_INFO("=================================================");

    uint16_t listenPort = 4000;
    std::string dbPath = "node_4000.db";

    if (argc >= 2) {
        listenPort = static_cast<uint16_t>(std::stoi(argv[1]));
        dbPath = std::format("node_{}.db", listenPort);
    }
    if (argc >= 3) {
        dbPath = argv[2];
    }

    auto runtimeRes = p2p::runtime::NodeBuilder()
        .withListenPort(listenPort)
        .withDatabase(dbPath)
        .build();

    if (!runtimeRes.isOk()) {
        LOG_CRITICAL("Failed to build NodeRuntime: {}", runtimeRes.error().toString());
        return 1;
    }

    p2p::runtime::NodeAPI api(runtimeRes.value());
    auto startRes = api.start();
    if (!startRes.isOk()) {
        LOG_CRITICAL("Failed to start NodeAPI: {}", startRes.error().toString());
        return 1;
    }

    // Subscribe to domain events
    api.eventBus()->subscribe<p2p::events::MessageReceivedEvent>([](const p2p::events::MessageReceivedEvent& ev) {
        std::cout << std::format("\n[INCOMING MESSAGE] From {}: {}\n> ", 
            ev.message.sender.toHex().substr(0, 8), ev.message.content.text) << std::flush;
    });

    auto identity = api.ownIdentity();
    std::cout << "\n=================================================" << std::endl;
    std::cout << " Node Started Successfully!" << std::endl;
    std::cout << " Port:    " << listenPort << std::endl;
    std::cout << " PeerId:  " << identity.peerId.toHex() << std::endl;
    std::cout << " PubKey:  " << identity.publicKey.toHex() << std::endl;
    std::cout << "=================================================" << std::endl;
    std::cout << "Commands:" << std::endl;
    std::cout << "  connect <ip> <port>      - Connect to a remote peer endpoint" << std::endl;
    std::cout << "  msg <peer_hex_id> <text> - Send direct encrypted chat message" << std::endl;
    std::cout << "  file <peer_hex_id> <path>- Send file with sliding window" << std::endl;
    std::cout << "  quit                     - Shutdown node" << std::endl;
    std::cout << "=================================================\n" << std::endl;

    std::string line;
    std::cout << "> " << std::flush;
    while (std::getline(std::cin, line)) {
        if (line.empty()) {
            std::cout << "> " << std::flush;
            continue;
        }

        std::stringstream ss(line);
        std::string cmd;
        ss >> cmd;

        if (cmd == "quit" || cmd == "exit") {
            break;
        } else if (cmd == "connect") {
            std::string ip;
            uint16_t port;
            if (ss >> ip >> port) {
                p2p::domain::PeerEndpoint ep{ip, port, p2p::common::Transport::Tcp};
                p2p::common::PeerId dummyId{}; // Will be discovered in handshake
                std::cout << "Connecting to " << ip << ":" << port << "..." << std::endl;
            }
        } else if (cmd == "msg") {
            std::string hexId;
            ss >> hexId;
            std::string text;
            std::getline(ss, text);
            if (!text.empty() && text.front() == ' ') text.erase(0, 1);

            try {
                auto targetId = p2p::common::PeerId::fromHex(hexId);
                auto res = api.sendMessage(targetId, text);
                if (res.isOk()) {
                    std::cout << "[SUCCESS] Message sent! ID: " << res.value().toHex() << std::endl;
                } else {
                    std::cout << "[ERROR] Send failed: " << res.error().toString() << std::endl;
                }
            } catch (const std::exception& ex) {
                std::cout << "[ERROR] Invalid peer hex ID: " << ex.what() << std::endl;
            }
        } else if (cmd == "file") {
            std::string hexId;
            std::string filePath;
            if (ss >> hexId >> filePath) {
                try {
                    auto targetId = p2p::common::PeerId::fromHex(hexId);
                    auto res = api.sendFile(targetId, filePath);
                    if (res.isOk()) {
                        std::cout << "[SUCCESS] File transfer initiated! TransferId: " << res.value().toHex() << std::endl;
                    } else {
                        std::cout << "[ERROR] File transfer failed: " << res.error().toString() << std::endl;
                    }
                } catch (const std::exception& ex) {
                    std::cout << "[ERROR] Invalid peer hex ID: " << ex.what() << std::endl;
                }
            }
        } else {
            std::cout << "Unknown command: " << cmd << std::endl;
        }

        std::cout << "> " << std::flush;
    }

    api.stop();
    return 0;
}
