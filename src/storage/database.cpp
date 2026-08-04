// ============================================================
// storage/database.cpp
// SQLite3 storage layer
// ============================================================

#include "storage/database.hpp"

#include <sqlite3.h>
#include <stdexcept>
#include <sstream>
#include <cstring>

#include <spdlog/spdlog.h>

namespace p2p::storage {

// ── Base64 helpers (for binary→text storage) ──────────────────
namespace {

static const char B64_CHARS[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64_encode(const Bytes& data) {
    std::string result;
    result.reserve(((data.size() + 2) / 3) * 4);

    for (std::size_t i = 0; i < data.size(); i += 3) {
        uint32_t val = (data[i] << 16)
                     | (i+1 < data.size() ? data[i+1] << 8 : 0)
                     | (i+2 < data.size() ? data[i+2]     : 0);
        result += B64_CHARS[(val >> 18) & 0x3F];
        result += B64_CHARS[(val >> 12) & 0x3F];
        result += (i+1 < data.size()) ? B64_CHARS[(val >> 6) & 0x3F] : '=';
        result += (i+2 < data.size()) ? B64_CHARS[ val       & 0x3F] : '=';
    }
    return result;
}

Bytes base64_decode(std::string_view s) {
    static uint8_t DECODE[256];
    static bool init = false;
    if (!init) {
        std::memset(DECODE, 0xFF, sizeof(DECODE));
        for (int i = 0; B64_CHARS[i]; ++i)
            DECODE[static_cast<unsigned char>(B64_CHARS[i])] = static_cast<uint8_t>(i);
        init = true;
    }

    Bytes result;
    result.reserve((s.size() / 4) * 3);

    for (std::size_t i = 0; i + 3 < s.size(); i += 4) {
        uint32_t a = DECODE[static_cast<unsigned char>(s[i])];
        uint32_t b = DECODE[static_cast<unsigned char>(s[i+1])];
        uint32_t c = DECODE[static_cast<unsigned char>(s[i+2])];
        uint32_t d = DECODE[static_cast<unsigned char>(s[i+3])];

        result.push_back(static_cast<uint8_t>((a << 2) | (b >> 4)));
        if (s[i+2] != '=') result.push_back(static_cast<uint8_t>((b << 4) | (c >> 2)));
        if (s[i+3] != '=') result.push_back(static_cast<uint8_t>((c << 6) | d));
    }
    return result;
}

std::string node_id_to_str(const NodeId& id) {
    return id.to_hex();
}

NodeId str_to_node_id(const std::string& s) {
    return NodeId::from_hex(s);
}

} // anonymous namespace

// ── RAII statement wrapper ────────────────────────────────────
struct StmtGuard {
    sqlite3_stmt* stmt{nullptr};
    ~StmtGuard() { if (stmt) sqlite3_finalize(stmt); }
};

// ── Constructor ───────────────────────────────────────────────

Database::Database(const std::string& path) : path_(path) {
    int rc = sqlite3_open(path.c_str(), &db_);
    if (rc != SQLITE_OK) {
        throw std::runtime_error("Database::open: " +
                                 std::string(sqlite3_errmsg(db_)));
    }

    // WAL mode for concurrent reads
    execute("PRAGMA journal_mode=WAL");
    execute("PRAGMA synchronous=NORMAL");
    execute("PRAGMA foreign_keys=ON");
    execute("PRAGMA temp_store=MEMORY");
    execute("PRAGMA cache_size=10000");

    migrate();
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

// ── Execute helper ────────────────────────────────────────────

void Database::execute(const char* sql) {
    char* errmsg = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errmsg);
    if (rc != SQLITE_OK) {
        std::string err = errmsg ? errmsg : "unknown";
        sqlite3_free(errmsg);
        throw std::runtime_error("Database::execute: " + err);
    }
}

sqlite3_stmt* Database::prepare(const char* sql) const {
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        throw std::runtime_error("Database::prepare: " +
                                 std::string(sqlite3_errmsg(db_)));
    }
    return stmt;
}

// ── Schema migration ──────────────────────────────────────────

void Database::migrate() {
    execute(R"sql(
        CREATE TABLE IF NOT EXISTS schema_version (
            version INTEGER NOT NULL
        );
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS identity (
            id              INTEGER PRIMARY KEY,
            alias           TEXT NOT NULL,
            ed25519_seed_b64 TEXT NOT NULL,
            ed25519_pub_b64 TEXT NOT NULL,
            created_at      INTEGER NOT NULL DEFAULT (strftime('%s','now') * 1000)
        );
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS peers (
            node_id         TEXT PRIMARY KEY,
            host            TEXT NOT NULL,
            port            INTEGER NOT NULL,
            last_seen_ms    INTEGER NOT NULL DEFAULT 0,
            fail_count      INTEGER NOT NULL DEFAULT 0,
            ed25519_pub_b64 TEXT NOT NULL DEFAULT ''
        );
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS messages (
            message_id      TEXT PRIMARY KEY,
            conversation_id TEXT NOT NULL,
            is_outgoing     INTEGER NOT NULL DEFAULT 0,
            ciphertext_b64  TEXT NOT NULL,
            nonce_b64       TEXT NOT NULL,
            sent_at_ms      INTEGER NOT NULL DEFAULT 0,
            received_at_ms  INTEGER NOT NULL DEFAULT 0,
            delivery_status INTEGER NOT NULL DEFAULT 0,
            content_preview TEXT NOT NULL DEFAULT ''
        );
        CREATE INDEX IF NOT EXISTS idx_messages_conv
            ON messages(conversation_id, sent_at_ms DESC);
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS groups (
            group_id        TEXT PRIMARY KEY,
            name            TEXT NOT NULL,
            group_key_b64   TEXT NOT NULL DEFAULT '',
            is_admin        INTEGER NOT NULL DEFAULT 0,
            created_at_ms   INTEGER NOT NULL DEFAULT 0
        );
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS group_members (
            group_id    TEXT NOT NULL,
            node_id     TEXT NOT NULL,
            PRIMARY KEY (group_id, node_id)
        );
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS file_transfers (
            transfer_id     TEXT PRIMARY KEY,
            is_outgoing     INTEGER NOT NULL DEFAULT 0,
            filename        TEXT NOT NULL,
            total_size      INTEGER NOT NULL DEFAULT 0,
            total_chunks    INTEGER NOT NULL DEFAULT 0,
            chunks_done     INTEGER NOT NULL DEFAULT 0,
            sha256_b64      TEXT NOT NULL DEFAULT '',
            local_path      TEXT NOT NULL DEFAULT '',
            state           INTEGER NOT NULL DEFAULT 0,
            started_at_ms   INTEGER NOT NULL DEFAULT 0,
            updated_at_ms   INTEGER NOT NULL DEFAULT 0
        );
    )sql");

    execute(R"sql(
        CREATE TABLE IF NOT EXISTS config (
            key     TEXT PRIMARY KEY,
            value   TEXT NOT NULL
        );
    )sql");
}

// ── Identity ──────────────────────────────────────────────────

void Database::save_identity(const StoredIdentity& id) {
    execute("DELETE FROM identity");
    StmtGuard g;
    g.stmt = prepare(
        "INSERT INTO identity (alias, ed25519_seed_b64, ed25519_pub_b64) "
        "VALUES (?, ?, ?)");

    sqlite3_bind_text(g.stmt, 1, id.alias.c_str(), -1, SQLITE_TRANSIENT);
    std::string seed_b64 = base64_encode(id.ed25519_seed);
    std::string pub_b64  = base64_encode(id.ed25519_pubkey);
    sqlite3_bind_text(g.stmt, 2, seed_b64.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(g.stmt, 3, pub_b64.c_str(),  -1, SQLITE_TRANSIENT);

    sqlite3_step(g.stmt);
}

std::optional<StoredIdentity> Database::load_identity() const {
    StmtGuard g;
    g.stmt = prepare(
        "SELECT alias, ed25519_seed_b64, ed25519_pub_b64 FROM identity LIMIT 1");

    if (sqlite3_step(g.stmt) != SQLITE_ROW) return std::nullopt;

    StoredIdentity id;
    id.alias = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0));
    id.ed25519_seed   = base64_decode(
        reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 1)));
    id.ed25519_pubkey = base64_decode(
        reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 2)));
    return id;
}

// ── Peers ─────────────────────────────────────────────────────

void Database::upsert_peer(const StoredPeer& peer) {
    StmtGuard g;
    g.stmt = prepare(
        "INSERT INTO peers (node_id, host, port, last_seen_ms, fail_count, ed25519_pub_b64) "
        "VALUES (?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(node_id) DO UPDATE SET "
        "  host=excluded.host, port=excluded.port, "
        "  last_seen_ms=excluded.last_seen_ms, "
        "  fail_count=excluded.fail_count, "
        "  ed25519_pub_b64=excluded.ed25519_pub_b64");

    std::string hex_id = node_id_to_str(peer.id);
    sqlite3_bind_text(g.stmt, 1, hex_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(g.stmt, 2, peer.host.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (g.stmt, 3, peer.port);

    int64_t last_seen_ms = std::chrono::duration_cast<Ms>(
        peer.last_seen.time_since_epoch()).count();
    sqlite3_bind_int64(g.stmt, 4, last_seen_ms);
    sqlite3_bind_int64(g.stmt, 5, peer.fail_count);

    std::string pub_b64 = base64_encode(peer.ed25519_pubkey);
    sqlite3_bind_text(g.stmt, 6, pub_b64.c_str(), -1, SQLITE_TRANSIENT);

    sqlite3_step(g.stmt);
}

void Database::remove_peer(const NodeId& id) {
    StmtGuard g;
    g.stmt = prepare("DELETE FROM peers WHERE node_id = ?");
    std::string hex_id = node_id_to_str(id);
    sqlite3_bind_text(g.stmt, 1, hex_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

std::vector<StoredPeer> Database::load_peers(int limit) const {
    StmtGuard g;
    g.stmt = prepare(
        "SELECT node_id, host, port, last_seen_ms, fail_count, ed25519_pub_b64 "
        "FROM peers ORDER BY last_seen_ms DESC LIMIT ?");
    sqlite3_bind_int(g.stmt, 1, limit);

    std::vector<StoredPeer> peers;
    while (sqlite3_step(g.stmt) == SQLITE_ROW) {
        StoredPeer p;
        p.id   = str_to_node_id(
            reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0)));
        p.host = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 1));
        p.port = static_cast<uint16_t>(sqlite3_column_int(g.stmt, 2));
        int64_t ts = sqlite3_column_int64(g.stmt, 3);
        p.last_seen = TimePoint{Ms{ts}};
        p.fail_count = sqlite3_column_int64(g.stmt, 4);
        p.ed25519_pubkey = base64_decode(
            reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 5)));
        peers.push_back(std::move(p));
    }
    return peers;
}

std::optional<StoredPeer> Database::find_peer(const NodeId& id) const {
    StmtGuard g;
    g.stmt = prepare(
        "SELECT node_id, host, port, last_seen_ms, fail_count, ed25519_pub_b64 "
        "FROM peers WHERE node_id = ?");
    std::string hex_id = node_id_to_str(id);
    sqlite3_bind_text(g.stmt, 1, hex_id.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(g.stmt) != SQLITE_ROW) return std::nullopt;

    StoredPeer p;
    p.id   = str_to_node_id(
        reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0)));
    p.host = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 1));
    p.port = static_cast<uint16_t>(sqlite3_column_int(g.stmt, 2));
    int64_t ts = sqlite3_column_int64(g.stmt, 3);
    p.last_seen  = TimePoint{Ms{ts}};
    p.fail_count = sqlite3_column_int64(g.stmt, 4);
    p.ed25519_pubkey = base64_decode(
        reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 5)));
    return p;
}

// ── Chat history ──────────────────────────────────────────────

void Database::insert_message(const ChatRecord& rec) {
    StmtGuard g;
    g.stmt = prepare(
        "INSERT OR IGNORE INTO messages "
        "(message_id, conversation_id, is_outgoing, ciphertext_b64, "
        " nonce_b64, sent_at_ms, received_at_ms, delivery_status, content_preview) "
        "VALUES (?,?,?,?,?,?,?,?,?)");

    sqlite3_bind_text(g.stmt, 1, rec.message_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(g.stmt, 2, rec.conversation_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (g.stmt, 3, rec.is_outgoing ? 1 : 0);
    sqlite3_bind_text(g.stmt, 4, rec.ciphertext_b64.c_str(), -1, SQLITE_TRANSIENT);
    std::string nonce_b64 = base64_encode(rec.nonce);
    sqlite3_bind_text(g.stmt, 5, nonce_b64.c_str(), -1, SQLITE_TRANSIENT);
    int64_t sent = std::chrono::duration_cast<Ms>(
        rec.sent_at.time_since_epoch()).count();
    sqlite3_bind_int64(g.stmt, 6, sent);
    int64_t recv = std::chrono::duration_cast<Ms>(
        rec.received_at.time_since_epoch()).count();
    sqlite3_bind_int64(g.stmt, 7, recv);
    sqlite3_bind_int  (g.stmt, 8, static_cast<int>(rec.status));
    sqlite3_bind_text (g.stmt, 9, rec.content_preview.c_str(), -1, SQLITE_TRANSIENT);

    sqlite3_step(g.stmt);
}

void Database::update_delivery_status(const std::string& message_id,
                                       DeliveryStatus status) {
    StmtGuard g;
    g.stmt = prepare(
        "UPDATE messages SET delivery_status=? WHERE message_id=?");
    sqlite3_bind_int (g.stmt, 1, static_cast<int>(status));
    sqlite3_bind_text(g.stmt, 2, message_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

std::vector<ChatRecord> Database::load_messages(
    const std::string& conversation_id, int limit, int offset) const
{
    StmtGuard g;
    g.stmt = prepare(
        "SELECT message_id, conversation_id, is_outgoing, ciphertext_b64, "
        "       nonce_b64, sent_at_ms, received_at_ms, delivery_status, content_preview "
        "FROM messages "
        "WHERE conversation_id=? "
        "ORDER BY sent_at_ms ASC "
        "LIMIT ? OFFSET ?");

    sqlite3_bind_text(g.stmt, 1, conversation_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (g.stmt, 2, limit);
    sqlite3_bind_int (g.stmt, 3, offset);

    std::vector<ChatRecord> records;
    while (sqlite3_step(g.stmt) == SQLITE_ROW) {
        ChatRecord r;
        r.message_id      = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0));
        r.conversation_id = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 1));
        r.is_outgoing     = sqlite3_column_int(g.stmt, 2) != 0;
        r.ciphertext_b64  = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 3));
        r.nonce           = base64_decode(
            reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 4)));
        int64_t sent = sqlite3_column_int64(g.stmt, 5);
        r.sent_at    = TimePoint{Ms{sent}};
        int64_t recv = sqlite3_column_int64(g.stmt, 6);
        r.received_at = TimePoint{Ms{recv}};
        r.status      = static_cast<DeliveryStatus>(sqlite3_column_int(g.stmt, 7));
        r.content_preview = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 8));
        records.push_back(std::move(r));
    }
    return records;
}

bool Database::message_exists(const std::string& message_id) const {
    StmtGuard g;
    g.stmt = prepare("SELECT 1 FROM messages WHERE message_id=? LIMIT 1");
    sqlite3_bind_text(g.stmt, 1, message_id.c_str(), -1, SQLITE_TRANSIENT);
    return sqlite3_step(g.stmt) == SQLITE_ROW;
}

// ── Groups ────────────────────────────────────────────────────

void Database::save_group(const StoredGroup& grp) {
    begin_transaction();
    try {
        StmtGuard g;
        g.stmt = prepare(
            "INSERT OR REPLACE INTO groups "
            "(group_id, name, group_key_b64, is_admin, created_at_ms) "
            "VALUES (?,?,?,?,?)");
        sqlite3_bind_text(g.stmt, 1, grp.group_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(g.stmt, 2, grp.name.c_str(), -1, SQLITE_TRANSIENT);
        std::string key_b64 = base64_encode(grp.group_key);
        sqlite3_bind_text(g.stmt, 3, key_b64.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int (g.stmt, 4, grp.is_admin ? 1 : 0);
        int64_t ts = std::chrono::duration_cast<Ms>(
            grp.created_at.time_since_epoch()).count();
        sqlite3_bind_int64(g.stmt, 5, ts);
        sqlite3_step(g.stmt);

        // Clear and re-insert members
        {
            StmtGuard del;
            del.stmt = prepare("DELETE FROM group_members WHERE group_id=?");
            sqlite3_bind_text(del.stmt, 1, grp.group_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(del.stmt);
        }
        for (auto& m : grp.members) {
            StmtGuard ins;
            ins.stmt = prepare(
                "INSERT OR IGNORE INTO group_members (group_id, node_id) VALUES (?,?)");
            sqlite3_bind_text(ins.stmt, 1, grp.group_id.c_str(), -1, SQLITE_TRANSIENT);
            std::string mid = node_id_to_str(m);
            sqlite3_bind_text(ins.stmt, 2, mid.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(ins.stmt);
        }
        commit();
    } catch (...) {
        rollback();
        throw;
    }
}

void Database::delete_group(const std::string& group_id) {
    StmtGuard g;
    g.stmt = prepare("DELETE FROM groups WHERE group_id=?");
    sqlite3_bind_text(g.stmt, 1, group_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);

    StmtGuard gm;
    gm.stmt = prepare("DELETE FROM group_members WHERE group_id=?");
    sqlite3_bind_text(gm.stmt, 1, group_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(gm.stmt);
}

std::vector<StoredGroup> Database::load_groups() const {
    StmtGuard g;
    g.stmt = prepare(
        "SELECT group_id, name, group_key_b64, is_admin, created_at_ms FROM groups");

    std::vector<StoredGroup> groups;
    while (sqlite3_step(g.stmt) == SQLITE_ROW) {
        StoredGroup grp;
        grp.group_id = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0));
        grp.name     = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 1));
        grp.group_key = base64_decode(
            reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 2)));
        grp.is_admin  = sqlite3_column_int(g.stmt, 3) != 0;
        int64_t ts    = sqlite3_column_int64(g.stmt, 4);
        grp.created_at = TimePoint{Ms{ts}};

        // Load members
        StmtGuard gm;
        gm.stmt = prepare(
            "SELECT node_id FROM group_members WHERE group_id=?");
        sqlite3_bind_text(gm.stmt, 1, grp.group_id.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(gm.stmt) == SQLITE_ROW) {
            grp.members.push_back(str_to_node_id(
                reinterpret_cast<const char*>(sqlite3_column_text(gm.stmt, 0))));
        }

        groups.push_back(std::move(grp));
    }
    return groups;
}

std::optional<StoredGroup> Database::find_group(
    const std::string& group_id) const
{
    auto all = load_groups();
    for (auto& g : all) {
        if (g.group_id == group_id) return g;
    }
    return std::nullopt;
}

void Database::update_group_key(const std::string& group_id,
                                  const Bytes& key) {
    StmtGuard g;
    g.stmt = prepare("UPDATE groups SET group_key_b64=? WHERE group_id=?");
    std::string key_b64 = base64_encode(key);
    sqlite3_bind_text(g.stmt, 1, key_b64.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(g.stmt, 2, group_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

void Database::add_group_member(const std::string& group_id,
                                  const NodeId& member) {
    StmtGuard g;
    g.stmt = prepare(
        "INSERT OR IGNORE INTO group_members (group_id, node_id) VALUES (?,?)");
    sqlite3_bind_text(g.stmt, 1, group_id.c_str(), -1, SQLITE_TRANSIENT);
    std::string mid = node_id_to_str(member);
    sqlite3_bind_text(g.stmt, 2, mid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

void Database::remove_group_member(const std::string& group_id,
                                     const NodeId& member) {
    StmtGuard g;
    g.stmt = prepare(
        "DELETE FROM group_members WHERE group_id=? AND node_id=?");
    sqlite3_bind_text(g.stmt, 1, group_id.c_str(), -1, SQLITE_TRANSIENT);
    std::string mid = node_id_to_str(member);
    sqlite3_bind_text(g.stmt, 2, mid.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

// ── File transfers ────────────────────────────────────────────

void Database::save_transfer(const FileTransferRecord& rec) {
    StmtGuard g;
    g.stmt = prepare(
        "INSERT OR REPLACE INTO file_transfers "
        "(transfer_id, is_outgoing, filename, total_size, total_chunks, "
        " chunks_done, sha256_b64, local_path, state, started_at_ms, updated_at_ms) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?)");

    sqlite3_bind_text(g.stmt, 1, rec.transfer_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (g.stmt, 2, rec.is_outgoing ? 1 : 0);
    sqlite3_bind_text(g.stmt, 3, rec.filename.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(g.stmt, 4, static_cast<int64_t>(rec.total_size));
    sqlite3_bind_int  (g.stmt, 5, static_cast<int>(rec.total_chunks));
    sqlite3_bind_int  (g.stmt, 6, static_cast<int>(rec.chunks_done));
    std::string sha_b64 = base64_encode(rec.sha256_hash);
    sqlite3_bind_text(g.stmt, 7, sha_b64.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(g.stmt, 8, rec.local_path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int (g.stmt, 9, static_cast<int>(rec.state));

    int64_t started = std::chrono::duration_cast<Ms>(
        rec.started_at.time_since_epoch()).count();
    int64_t updated = std::chrono::duration_cast<Ms>(
        rec.updated_at.time_since_epoch()).count();
    sqlite3_bind_int64(g.stmt, 10, started);
    sqlite3_bind_int64(g.stmt, 11, updated);

    sqlite3_step(g.stmt);
}

void Database::update_transfer_progress(const std::string& transfer_id,
                                          uint32_t chunks_done, uint8_t state) {
    StmtGuard g;
    g.stmt = prepare(
        "UPDATE file_transfers SET chunks_done=?, state=?, "
        "updated_at_ms=? WHERE transfer_id=?");
    sqlite3_bind_int (g.stmt, 1, static_cast<int>(chunks_done));
    sqlite3_bind_int (g.stmt, 2, static_cast<int>(state));
    sqlite3_bind_int64(g.stmt, 3, now_ms());
    sqlite3_bind_text(g.stmt, 4, transfer_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

std::optional<FileTransferRecord> Database::find_transfer(
    const std::string& transfer_id) const
{
    StmtGuard g;
    g.stmt = prepare(
        "SELECT transfer_id, is_outgoing, filename, total_size, total_chunks, "
        "       chunks_done, sha256_b64, local_path, state, started_at_ms, updated_at_ms "
        "FROM file_transfers WHERE transfer_id=?");
    sqlite3_bind_text(g.stmt, 1, transfer_id.c_str(), -1, SQLITE_TRANSIENT);

    if (sqlite3_step(g.stmt) != SQLITE_ROW) return std::nullopt;

    FileTransferRecord r;
    r.transfer_id   = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0));
    r.is_outgoing   = sqlite3_column_int(g.stmt, 1) != 0;
    r.filename      = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 2));
    r.total_size    = static_cast<uint64_t>(sqlite3_column_int64(g.stmt, 3));
    r.total_chunks  = static_cast<uint32_t>(sqlite3_column_int(g.stmt, 4));
    r.chunks_done   = static_cast<uint32_t>(sqlite3_column_int(g.stmt, 5));
    r.sha256_hash   = base64_decode(
        reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 6)));
    r.local_path    = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 7));
    r.state         = static_cast<uint8_t>(sqlite3_column_int(g.stmt, 8));
    int64_t started = sqlite3_column_int64(g.stmt, 9);
    r.started_at    = TimePoint{Ms{started}};
    int64_t updated = sqlite3_column_int64(g.stmt, 10);
    r.updated_at    = TimePoint{Ms{updated}};
    return r;
}

std::vector<FileTransferRecord> Database::incomplete_transfers() const {
    StmtGuard g;
    g.stmt = prepare(
        "SELECT transfer_id, is_outgoing, filename, total_size, total_chunks, "
        "       chunks_done, sha256_b64, local_path, state, started_at_ms, updated_at_ms "
        "FROM file_transfers WHERE state IN (0,1,2)");

    std::vector<FileTransferRecord> records;
    while (sqlite3_step(g.stmt) == SQLITE_ROW) {
        FileTransferRecord r;
        r.transfer_id  = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0));
        r.is_outgoing  = sqlite3_column_int(g.stmt, 1) != 0;
        r.filename     = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 2));
        r.total_size   = static_cast<uint64_t>(sqlite3_column_int64(g.stmt, 3));
        r.total_chunks = static_cast<uint32_t>(sqlite3_column_int(g.stmt, 4));
        r.chunks_done  = static_cast<uint32_t>(sqlite3_column_int(g.stmt, 5));
        r.sha256_hash  = base64_decode(
            reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 6)));
        r.local_path   = reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 7));
        r.state        = static_cast<uint8_t>(sqlite3_column_int(g.stmt, 8));
        records.push_back(std::move(r));
    }
    return records;
}

// ── Config ────────────────────────────────────────────────────

void Database::set_config(const std::string& key, const std::string& value) {
    StmtGuard g;
    g.stmt = prepare("INSERT OR REPLACE INTO config (key, value) VALUES (?,?)");
    sqlite3_bind_text(g.stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(g.stmt, 2, value.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(g.stmt);
}

std::optional<std::string> Database::get_config(const std::string& key) const {
    StmtGuard g;
    g.stmt = prepare("SELECT value FROM config WHERE key=?");
    sqlite3_bind_text(g.stmt, 1, key.c_str(), -1, SQLITE_TRANSIENT);
    if (sqlite3_step(g.stmt) != SQLITE_ROW) return std::nullopt;
    return std::string(
        reinterpret_cast<const char*>(sqlite3_column_text(g.stmt, 0)));
}

// ── Transactions ──────────────────────────────────────────────

void Database::begin_transaction() { execute("BEGIN"); }
void Database::commit()             { execute("COMMIT"); }
void Database::rollback()           { execute("ROLLBACK"); }

} // namespace p2p::storage
