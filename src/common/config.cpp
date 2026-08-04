// ============================================================
// common/config.cpp
// JSON config load/save using nlohmann/json
// ============================================================

#include "common/config.hpp"

#include <fstream>
#include <stdexcept>

#include <nlohmann/json.hpp>
using json = nlohmann::json;

namespace p2p {

Config Config::load(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        throw std::runtime_error("Config::load: cannot open " + path);
    }

    json j;
    f >> j;

    Config cfg;

    // Identity
    if (j.contains("node_alias"))  cfg.node_alias  = j["node_alias"].get<std::string>();
    if (j.contains("data_dir"))    cfg.data_dir    = j["data_dir"].get<std::string>();

    // Network
    if (j.contains("tcp_port"))    cfg.tcp_port    = j["tcp_port"].get<uint16_t>();
    if (j.contains("udp_port"))    cfg.udp_port    = j["udp_port"].get<uint16_t>();
    if (j.contains("listen_host")) cfg.listen_host = j["listen_host"].get<std::string>();

    // Bootstrap nodes
    if (j.contains("bootstrap_nodes")) {
        for (auto& bn : j["bootstrap_nodes"]) {
            BootstrapNode node;
            node.host = bn["host"].get<std::string>();
            node.port = bn["port"].get<uint16_t>();
            cfg.bootstrap_nodes.push_back(node);
        }
    }

    // DHT
    if (j.contains("kademlia_k"))               cfg.kademlia_k               = j["kademlia_k"];
    if (j.contains("kademlia_alpha"))           cfg.kademlia_alpha           = j["kademlia_alpha"];
    if (j.contains("bucket_refresh_seconds"))  cfg.bucket_refresh_seconds   = j["bucket_refresh_seconds"];
    if (j.contains("value_ttl_seconds"))       cfg.value_ttl_seconds        = j["value_ttl_seconds"];

    // Transport
    if (j.contains("heartbeat_seconds"))        cfg.heartbeat_seconds       = j["heartbeat_seconds"];
    if (j.contains("peer_timeout_seconds"))     cfg.peer_timeout_seconds    = j["peer_timeout_seconds"];
    if (j.contains("max_reconnect_attempts"))   cfg.max_reconnect_attempts  = j["max_reconnect_attempts"];
    if (j.contains("reconnect_backoff_ms"))     cfg.reconnect_backoff_ms    = j["reconnect_backoff_ms"];
    if (j.contains("enable_compression"))       cfg.enable_compression      = j["enable_compression"];

    // NAT
    if (j.contains("stun_server"))     cfg.stun_server    = j["stun_server"].get<std::string>();
    if (j.contains("stun_port"))       cfg.stun_port      = j["stun_port"].get<uint16_t>();
    if (j.contains("turn_server"))     cfg.turn_server    = j["turn_server"].get<std::string>();
    if (j.contains("turn_port"))       cfg.turn_port      = j["turn_port"].get<uint16_t>();
    if (j.contains("turn_username"))   cfg.turn_username  = j["turn_username"].get<std::string>();
    if (j.contains("turn_password"))   cfg.turn_password  = j["turn_password"].get<std::string>();

    // Logging
    if (j.contains("log_level"))  cfg.log_level  = j["log_level"].get<std::string>();
    if (j.contains("log_file"))   cfg.log_file   = j["log_file"].get<std::string>();

    // Storage
    if (j.contains("db_filename")) cfg.db_filename = j["db_filename"].get<std::string>();

    // File transfer
    if (j.contains("file_chunk_size"))       cfg.file_chunk_size       = j["file_chunk_size"];
    if (j.contains("max_parallel_chunks"))   cfg.max_parallel_chunks   = j["max_parallel_chunks"];
    if (j.contains("download_dir"))          cfg.download_dir          = j["download_dir"].get<std::string>();

    return cfg;
}

void Config::save(const std::string& path) const {
    json j;

    j["node_alias"]  = node_alias;
    j["data_dir"]    = data_dir;
    j["tcp_port"]    = tcp_port;
    j["udp_port"]    = udp_port;
    j["listen_host"] = listen_host;

    j["bootstrap_nodes"] = json::array();
    for (auto& bn : bootstrap_nodes) {
        j["bootstrap_nodes"].push_back({{"host", bn.host}, {"port", bn.port}});
    }

    j["kademlia_k"]             = kademlia_k;
    j["kademlia_alpha"]         = kademlia_alpha;
    j["bucket_refresh_seconds"] = bucket_refresh_seconds;
    j["value_ttl_seconds"]      = value_ttl_seconds;

    j["heartbeat_seconds"]      = heartbeat_seconds;
    j["peer_timeout_seconds"]   = peer_timeout_seconds;
    j["max_reconnect_attempts"] = max_reconnect_attempts;
    j["reconnect_backoff_ms"]   = reconnect_backoff_ms;
    j["enable_compression"]     = enable_compression;

    j["stun_server"]    = stun_server;
    j["stun_port"]      = stun_port;
    j["turn_server"]    = turn_server;
    j["turn_port"]      = turn_port;
    j["turn_username"]  = turn_username;
    j["turn_password"]  = turn_password;

    j["log_level"]  = log_level;
    j["log_file"]   = log_file;

    j["db_filename"]          = db_filename;
    j["file_chunk_size"]      = file_chunk_size;
    j["max_parallel_chunks"]  = max_parallel_chunks;
    j["download_dir"]         = download_dir;

    std::ofstream f(path);
    if (!f.is_open()) {
        throw std::runtime_error("Config::save: cannot write " + path);
    }
    f << j.dump(4) << '\n';
}

Config Config::make_default() {
    Config cfg;
    cfg.node_alias  = "peer";
    cfg.data_dir    = ".";
    cfg.tcp_port    = 9000;
    cfg.udp_port    = 9001;
    cfg.listen_host = "0.0.0.0";
    cfg.stun_server = "stun.l.google.com";
    cfg.stun_port   = 19302;
    cfg.log_level   = "info";
    cfg.log_file    = "p2p_chat.log";
    cfg.db_filename = "p2p_chat.db";
    cfg.download_dir = "downloads";
    return cfg;
}

} // namespace p2p
