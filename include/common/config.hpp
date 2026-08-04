#pragma once

// ============================================================
// common/config.hpp
// JSON-based configuration loaded at startup
// ============================================================

#include <cstdint>
#include <string>
#include <vector>

namespace p2p {

struct BootstrapNode {
    std::string host;
    uint16_t    port{0};
};

struct Config {
    // ── Identity ──────────────────────────────────────────────
    std::string node_alias;          // human-readable name
    std::string data_dir;            // where to store DB + keys

    // ── Network ───────────────────────────────────────────────
    uint16_t    tcp_port{9000};
    uint16_t    udp_port{9001};
    std::string listen_host{"0.0.0.0"};

    // ── Bootstrap ─────────────────────────────────────────────
    std::vector<BootstrapNode> bootstrap_nodes;

    // ── DHT ───────────────────────────────────────────────────
    int  kademlia_k{20};
    int  kademlia_alpha{3};
    int  bucket_refresh_seconds{3600};
    int  value_ttl_seconds{86400};

    // ── Transport ─────────────────────────────────────────────
    int  heartbeat_seconds{30};
    int  peer_timeout_seconds{120};
    int  max_reconnect_attempts{10};
    int  reconnect_backoff_ms{1000};
    bool enable_compression{true};

    // ── NAT ───────────────────────────────────────────────────
    std::string stun_server{"stun.l.google.com"};
    uint16_t    stun_port{19302};
    std::string turn_server;
    uint16_t    turn_port{3478};
    std::string turn_username;
    std::string turn_password;

    // ── Logging ───────────────────────────────────────────────
    std::string log_level{"info"};
    std::string log_file{"p2p_chat.log"};

    // ── Storage ───────────────────────────────────────────────
    std::string db_filename{"p2p_chat.db"};

    // ── File Transfer ─────────────────────────────────────────
    int  file_chunk_size{65536};
    int  max_parallel_chunks{4};
    std::string download_dir{"downloads"};

    // ── Load from JSON file ───────────────────────────────────
    static Config load(const std::string& path);

    // ── Save to JSON file ─────────────────────────────────────
    void save(const std::string& path) const;

    // ── Create a reasonable default config ────────────────────
    static Config make_default();
};

} // namespace p2p
