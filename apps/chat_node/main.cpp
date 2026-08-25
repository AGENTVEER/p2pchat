// apps/chat_node/main.cpp
//
// P2P Chat Node — command-line entry point.
// Usage:
//   chat_node [--port PORT] [--db PATH] [--storage DIR] [--bootstrap HOST:PORT]
//
// Interactive commands once running:
//   /connect <hex-peer-id> <host:port>
//   /msg <hex-peer-id> <text>
//   /group create <name> [<hex-peer-id>...]
//   /group msg <hex-group-id> <text>
//   /send <hex-peer-id> <filepath>
//   /peers
//   /quit

#include "p2p/api/NodeAPI.hpp"
#include "p2p/composition/NodeRuntime.hpp"
#include "p2p/domain/events/MessageEvents.hpp"
#include "p2p/domain/events/PeerEvents.hpp"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

#include <csignal>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::atomic<bool> g_quit{false};

void signalHandler(int sig) {
    spdlog::info("Received signal {}, shutting down...", sig);
    g_quit = true;
}

/// Parse "host:port" into a PeerEndpoint
p2p::PeerEndpoint parseEndpoint(const std::string& s) {
    auto colon = s.rfind(':');
    if (colon == std::string::npos || colon + 1 >= s.size()) {
        return p2p::PeerEndpoint{"127.0.0.1", 7777, p2p::Transport::TCP};
    }
    std::string host = s.substr(0, colon);
    std::uint16_t port = static_cast<std::uint16_t>(std::stoi(s.substr(colon + 1)));
    return p2p::PeerEndpoint{host, port, p2p::Transport::TCP};
}

/// Hex string → PeerId (40 hex chars = 20 bytes)
p2p::PeerId parseHexPeerId(const std::string& hex) {
    p2p::PeerId id{};
    if (hex.size() < 40) return id;
    for (std::size_t i = 0; i < 20; ++i) {
        unsigned int byte = 0;
        std::sscanf(hex.c_str() + i * 2, "%02x", &byte);
        id.value[i] = static_cast<std::byte>(byte);
    }
    return id;
}

void printHelp() {
    std::cout <<
        "Commands:\n"
        "  /connect <peer-id-hex> <host:port>    Connect to a peer\n"
        "  /msg <peer-id-hex> <text>             Send direct message\n"
        "  /group create <name> [peer-ids...]    Create a group\n"
        "  /group msg <group-id-hex> <text>      Send group message\n"
        "  /send <peer-id-hex> <filepath>        Send a file\n"
        "  /peers                                List known peers\n"
        "  /join <host:port>                     Join DHT via bootstrap\n"
        "  /id                                   Print own peer ID\n"
        "  /help                                 Show this help\n"
        "  /quit                                 Exit\n"
        "\n";
}

void runInteractiveLoop(p2p::NodeAPI& api) {
    printHelp();

    std::string line;
    while (!g_quit && std::getline(std::cin, line)) {
        if (line.empty()) continue;

        std::istringstream ss{line};
        std::string cmd;
        ss >> cmd;

        if (cmd == "/quit" || cmd == "/q") {
            g_quit = true;
            break;

        } else if (cmd == "/id") {
            std::cout << "Self ID: " << api.selfId().toHex() << "\n";

        } else if (cmd == "/help") {
            printHelp();

        } else if (cmd == "/peers") {
            auto res = api.listPeers();
            if (!res.has_value()) {
                std::cerr << "Error listing peers: " << res.error().message << "\n";
            } else {
                std::cout << "Known peers (" << res->size() << "):\n";
                for (const auto& p : *res) {
                    std::cout << "  " << p.peerId.toHex() << "  (last seen "
                              << p.lastSeen.epochMs << " ms)\n";
                }
            }

        } else if (cmd == "/connect") {
            std::string hexId, epStr;
            ss >> hexId >> epStr;
            auto peerId = parseHexPeerId(hexId);
            auto ep = parseEndpoint(epStr);
            std::array<p2p::PeerEndpoint, 1> eps{ep};
            auto res = api.connectToPeer(peerId, eps);
            if (!res.has_value()) {
                std::cerr << "Connect failed: " << res.error().message << "\n";
            } else {
                std::cout << "Connected to " << hexId << "\n";
            }

        } else if (cmd == "/msg") {
            std::string hexId;
            ss >> hexId;
            std::string text;
            std::getline(ss, text);
            if (!text.empty() && text.front() == ' ') text = text.substr(1);

            auto peerId = parseHexPeerId(hexId);
            auto res = api.sendMessage(peerId, text);
            if (!res.has_value()) {
                std::cerr << "Send failed: " << res.error().message << "\n";
            } else {
                std::cout << "Sent: " << res->toHex() << "\n";
            }

        } else if (cmd == "/group") {
            std::string sub;
            ss >> sub;

            if (sub == "create") {
                std::string name;
                ss >> name;
                std::vector<p2p::PeerId> members;
                std::string hexId;
                while (ss >> hexId) {
                    members.push_back(parseHexPeerId(hexId));
                }
                auto res = api.createGroup(name, members);
                if (!res.has_value()) {
                    std::cerr << "Create group failed: " << res.error().message << "\n";
                } else {
                    std::cout << "Group created: " << res->toHex() << "\n";
                }

            } else if (sub == "msg") {
                std::string hexGroupId;
                ss >> hexGroupId;
                std::string text;
                std::getline(ss, text);
                if (!text.empty() && text.front() == ' ') text = text.substr(1);

                p2p::GroupId gId{};
                auto hexPeer = parseHexPeerId(hexGroupId);
                std::copy_n(hexPeer.value.begin(), std::min(hexPeer.value.size(), gId.value.size()), gId.value.begin());

                auto res = api.sendGroupMessage(gId, text);
                if (!res.has_value()) {
                    std::cerr << "Group send failed: " << res.error().message << "\n";
                } else {
                    std::cout << "Group msg sent: " << res->toHex() << "\n";
                }
            }

        } else if (cmd == "/send") {
            std::string hexId, filePath;
            ss >> hexId >> filePath;
            auto peerId = parseHexPeerId(hexId);
            auto res = api.sendFile(peerId, filePath);
            if (!res.has_value()) {
                std::cerr << "File send failed: " << res.error().message << "\n";
            } else {
                std::cout << "Transfer started: " << res->toHex() << "\n";
            }

        } else if (cmd == "/join") {
            std::string epStr;
            ss >> epStr;
            auto ep = parseEndpoint(epStr);
            auto res = api.joinDHTNetwork(ep);
            if (!res.has_value()) {
                std::cerr << "DHT join failed: " << res.error().message << "\n";
            } else {
                std::cout << "Joined DHT via " << epStr << "\n";
            }

        } else {
            std::cerr << "Unknown command. Type /help for usage.\n";
        }
    }
}

}  // anonymous namespace

int main(int argc, char* argv[]) {
    // ── Signal handling ────────────────────────────────────────────────────────
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // ── Logger setup ───────────────────────────────────────────────────────────
    auto console = spdlog::stdout_color_mt("console");
    spdlog::set_default_logger(console);
    spdlog::set_pattern("[%H:%M:%S] [%^%l%$] %v");
    spdlog::set_level(spdlog::level::info);

    // ── Parse CLI args ─────────────────────────────────────────────────────────
    p2p::NodeConfig cfg;
    std::string bootstrapEp;

    for (int i = 1; i < argc; ++i) {
        std::string arg{argv[i]};
        if ((arg == "--port" || arg == "-p") && i + 1 < argc) {
            cfg.listenPort = static_cast<std::uint16_t>(std::stoi(argv[++i]));
        } else if ((arg == "--db") && i + 1 < argc) {
            cfg.dbPath = argv[++i];
        } else if ((arg == "--storage") && i + 1 < argc) {
            cfg.storageRoot = argv[++i];
        } else if ((arg == "--bootstrap" || arg == "-b") && i + 1 < argc) {
            bootstrapEp = argv[++i];
        } else if ((arg == "--threads" || arg == "-t") && i + 1 < argc) {
            cfg.threadCount = static_cast<std::uint32_t>(std::stoi(argv[++i]));
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "P2P Chat Node\n"
                      << "Usage: " << argv[0] << " [options]\n"
                      << "  --port, -p PORT       Listen port (default: 7777)\n"
                      << "  --db PATH             SQLite database path\n"
                      << "  --storage DIR         File storage root directory\n"
                      << "  --bootstrap, -b HOST:PORT  Bootstrap DHT peer\n"
                      << "  --threads, -t N       Worker thread count\n";
            return 0;
        }
    }

    // ── Build and start node ───────────────────────────────────────────────────
    auto runtime = std::make_unique<p2p::NodeRuntime>(cfg);
    p2p::NodeAPI api{std::move(runtime)};

    auto startRes = api.start();
    if (!startRes.has_value()) {
        spdlog::error("Failed to start node: {}", startRes.error().message);
        return 1;
    }

    spdlog::info("P2P Chat Node started. Self ID: {}", api.selfId().toHex());

    // ── Subscribe to events ────────────────────────────────────────────────────
    api.on<p2p::MessageReceivedEvent>([](const p2p::MessageReceivedEvent& e) {
        std::cout << "\n[MSG from " << e.message.sender.toHex().substr(0, 8)
                  << "...]: " << e.message.content.text << "\n> " << std::flush;
    });

    api.on<p2p::PeerConnectedEvent>([](const p2p::PeerConnectedEvent& e) {
        std::cout << "\n[PEER CONNECTED: " << e.peerId.toHex().substr(0, 8) << "...]\n> " << std::flush;
    });

    api.on<p2p::PeerDisconnectedEvent>([](const p2p::PeerDisconnectedEvent& e) {
        std::cout << "\n[PEER DISCONNECTED: " << e.peerId.toHex().substr(0, 8) << "...]\n> " << std::flush;
    });

    // ── Optional DHT bootstrap ─────────────────────────────────────────────────
    if (!bootstrapEp.empty()) {
        auto ep = parseEndpoint(bootstrapEp);
        auto res = api.joinDHTNetwork(ep);
        if (!res.has_value()) {
            spdlog::warn("DHT bootstrap failed: {}", res.error().message);
        } else {
            spdlog::info("Joined DHT network via {}", bootstrapEp);
        }
    }

    // ── Interactive REPL ───────────────────────────────────────────────────────
    std::cout << "P2P Chat ready. Type /help for commands.\n> " << std::flush;
    runInteractiveLoop(api);

    api.stop();
    spdlog::info("Goodbye.");
    return 0;
}
