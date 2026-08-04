#pragma once

// ============================================================
// storage/database.hpp
// SQLite3-backed persistent store for:
//   - Identity (seed, alias)
//   - Known peers + routing cache
//   - Chat history
//   - Group membership + keys
//   - File transfer state
//   - Configuration overrides
//
// Thread-safe: uses a single serialized sqlite3 connection with
// WAL journal mode for concurrent reads.
// ============================================================

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "common/types.hpp"
#include "crypto/crypto_manager.hpp"

struct sqlite3;
struct sqlite3_stmt;

namespace p2p::storage {

// ── Domain objects ────────────────────────────────────────────

struct StoredIdentity {
    std::string alias;
    Bytes       ed25519_seed;   // 32-byte seed for key derivation
    Bytes       ed25519_pubkey; // 32 bytes
};

struct StoredPeer {
    NodeId      id;
    std::string host;
    uint16_t    port{0};
    TimePoint   last_seen{};
    int64_t     fail_count{0};
    Bytes       ed25519_pubkey; // if known
};

struct ChatRecord {
    std::string message_id;
    std::string conversation_id;  // hex(remote_node_id) or group_id
    bool        is_outgoing{false};
    std::string ciphertext_b64;   // stored encrypted
    Bytes       nonce;
    TimePoint   sent_at{};
    TimePoint   received_at{};
    DeliveryStatus status{DeliveryStatus::Sent};
    std::string content_preview;  // plaintext preview (optional, encrypted store)
};

struct StoredGroup {
    std::string group_id;
    std::string name;
    std::vector<NodeId> members;
    Bytes       group_key;      // AES-256 key, encrypted with our identity
    bool        is_admin{false};
    TimePoint   created_at{};
};

struct FileTransferRecord {
    std::string transfer_id;
    bool        is_outgoing{false};
    std::string filename;
    uint64_t    total_size{0};
    uint32_t    total_chunks{0};
    uint32_t    chunks_done{0};
    Bytes       sha256_hash;
    std::string local_path;
    uint8_t     state{0};       // maps to FileTransferState enum
    TimePoint   started_at{};
    TimePoint   updated_at{};
};

// ── Database ──────────────────────────────────────────────────
class Database {
public:
    explicit Database(const std::string& path);
    ~Database();

    // Non-copyable
    Database(const Database&)            = delete;
    Database& operator=(const Database&) = delete;

    // ── Schema ────────────────────────────────────────────────
    void migrate();

    // ── Identity ──────────────────────────────────────────────
    void             save_identity(const StoredIdentity& id);
    std::optional<StoredIdentity> load_identity() const;

    // ── Peers ─────────────────────────────────────────────────
    void             upsert_peer(const StoredPeer& peer);
    void             remove_peer(const NodeId& id);
    std::vector<StoredPeer> load_peers(int limit = 500) const;
    std::optional<StoredPeer> find_peer(const NodeId& id) const;

    // ── Chat history ──────────────────────────────────────────
    void             insert_message(const ChatRecord& rec);
    void             update_delivery_status(const std::string& message_id,
                                            DeliveryStatus status);
    std::vector<ChatRecord> load_messages(const std::string& conversation_id,
                                          int limit = 100,
                                          int offset = 0) const;
    bool             message_exists(const std::string& message_id) const;

    // ── Groups ────────────────────────────────────────────────
    void             save_group(const StoredGroup& grp);
    void             delete_group(const std::string& group_id);
    std::vector<StoredGroup> load_groups() const;
    std::optional<StoredGroup> find_group(const std::string& group_id) const;
    void             update_group_key(const std::string& group_id, const Bytes& key);
    void             add_group_member(const std::string& group_id, const NodeId& member);
    void             remove_group_member(const std::string& group_id, const NodeId& member);

    // ── File transfers ────────────────────────────────────────
    void             save_transfer(const FileTransferRecord& rec);
    void             update_transfer_progress(const std::string& transfer_id,
                                              uint32_t chunks_done,
                                              uint8_t state);
    std::optional<FileTransferRecord> find_transfer(
        const std::string& transfer_id) const;
    std::vector<FileTransferRecord> incomplete_transfers() const;

    // ── Config ────────────────────────────────────────────────
    void             set_config(const std::string& key, const std::string& value);
    std::optional<std::string> get_config(const std::string& key) const;

    // ── Utility ───────────────────────────────────────────────
    void begin_transaction();
    void commit();
    void rollback();

private:
    void execute(const char* sql);
    sqlite3_stmt* prepare(const char* sql) const;

    sqlite3*     db_{nullptr};
    std::string  path_;
};

} // namespace p2p::storage
