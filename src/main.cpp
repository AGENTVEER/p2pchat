// ============================================================
// main.cpp
// Interactive CLI entry point for the P2P Chat Application
// ============================================================

#include <iostream>
#include <string>
#include <vector>
#include <sstream>

#include "chat/p2p_node.hpp"
#include "common/config.hpp"

void print_help() {
    std::cout << "\n============================================\n"
              << "          P2P Chat CLI Commands             \n"
              << "============================================\n"
              << "  help                           - Show this help menu\n"
              << "  info                           - Show node ID & endpoint info\n"
              << "  msg <recipient_node_id> <text> - Send private chat message\n"
              << "  mkgroup <name> <peer1> <peer2> - Create a group chat\n"
              << "  gmsg <group_id> <text>         - Send group chat message\n"
              << "  sendfile <recipient_id> <path> - Send file to peer\n"
              << "  quit                           - Exit application\n"
              << "============================================\n\n";
}

int main(int argc, char* argv[]) {
    std::string config_path = "config.json";
    if (argc > 1) {
        config_path = argv[1];
    }

    p2p::Config cfg;
    try {
        cfg = p2p::Config::load(config_path);
    } catch (...) {
        std::cout << "[INFO] Loading default configuration...\n";
        cfg = p2p::Config::make_default();
    }

    p2p::P2PNode node(cfg);

    node.on_message_received([](p2p::NodeId from, std::string msg_id, std::string text, int64_t /*ts*/) {
        std::cout << "\n\033[1;32m[MSG from " << from.to_hex().substr(0, 8) << "...]: " << text << "\033[0m\n> " << std::flush;
    });

    node.on_group_message_received([](std::string group_id, p2p::NodeId from, std::string msg_id, std::string text, int64_t /*ts*/) {
        std::cout << "\n\033[1;35m[GROUP " << group_id.substr(0, 8) << " from " << from.to_hex().substr(0, 8) << "]: " << text << "\033[0m\n> " << std::flush;
    });

    node.on_file_progress([](const std::string& transfer_id, uint32_t done, uint32_t total, p2p::chat::TransferState state) {
        std::cout << "\r[FILE " << transfer_id.substr(0, 8) << "] " << done << "/" << total << " chunks ("
                  << (done * 100 / (total ? total : 1)) << "%) " << std::flush;
        if (done == total || state == p2p::chat::TransferState::Completed) {
            std::cout << " -> COMPLETE!\n> " << std::flush;
        }
    });

    node.init();
    node.start();

    std::cout << "\n============================================\n";
    std::cout << " P2P Chat Application Node Started!         \n";
    std::cout << " Node ID: " << node.self_id_hex() << "\n";
    std::cout << " Alias  : " << node.alias() << "\n";
    std::cout << "============================================\n";
    print_help();

    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) break;
        if (line.empty()) continue;

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "quit" || cmd == "exit") {
            break;
        } else if (cmd == "help") {
            print_help();
        } else if (cmd == "info") {
            std::cout << "Node ID: " << node.self_id_hex() << "\n"
                      << "Alias  : " << node.alias() << "\n";
        } else if (cmd == "msg") {
            std::string recipient, text;
            iss >> recipient;
            std::getline(iss, text);
            if (!text.empty() && text[0] == ' ') text.erase(0, 1);
            if (recipient.empty() || text.empty()) {
                std::cout << "Usage: msg <recipient_node_id> <text>\n";
            } else {
                std::string mid = node.send_message(recipient, text);
                std::cout << "Sent message ID: " << mid << "\n";
            }
        } else if (cmd == "mkgroup") {
            std::string name, peer;
            iss >> name;
            std::vector<std::string> members;
            while (iss >> peer) members.push_back(peer);
            if (name.empty()) {
                std::cout << "Usage: mkgroup <name> <peer1> [peer2 ...]\n";
            } else {
                std::string gid = node.create_group(name, members);
                std::cout << "Group created. ID: " << gid << "\n";
            }
        } else if (cmd == "gmsg") {
            std::string group_id, text;
            iss >> group_id;
            std::getline(iss, text);
            if (!text.empty() && text[0] == ' ') text.erase(0, 1);
            if (group_id.empty() || text.empty()) {
                std::cout << "Usage: gmsg <group_id> <text>\n";
            } else {
                std::string mid = node.send_group_message(group_id, text);
                std::cout << "Sent group message ID: " << mid << "\n";
            }
        } else if (cmd == "sendfile") {
            std::string recipient, path;
            iss >> recipient >> path;
            if (recipient.empty() || path.empty()) {
                std::cout << "Usage: sendfile <recipient_id> <filepath>\n";
            } else {
                std::string tid = node.send_file(recipient, path);
                std::cout << "Initiated transfer ID: " << tid << "\n";
            }
        } else {
            std::cout << "Unknown command. Type 'help' for options.\n";
        }
    }

    std::cout << "Shutting down P2P Node...\n";
    node.stop();
    return 0;
}
