-- 001_initial.sql
-- Initial database schema for P2P Chat application

CREATE TABLE IF NOT EXISTS identities (
    peer_id    BLOB PRIMARY KEY,     -- 20 bytes (PeerId)
    public_key BLOB NOT NULL,        -- 32 bytes (Ed25519)
    private_key BLOB NOT NULL        -- 64 bytes (Ed25519 seed+pub or encrypted)
);

CREATE TABLE IF NOT EXISTS profile (
    id    INTEGER PRIMARY KEY CHECK (id = 1), -- Singleton row
    alias TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS peers (
    peer_id    BLOB PRIMARY KEY,     -- 20 bytes
    public_key BLOB NOT NULL,        -- 32 bytes
    alias      TEXT,
    endpoints  TEXT,                  -- JSON: [{"address":"...","port":4000,"transport":"TCP"}]
    last_seen  INTEGER NOT NULL,     -- Epoch ms
    fail_count INTEGER DEFAULT 0
);

CREATE TABLE IF NOT EXISTS conversations (
    conversation_id BLOB PRIMARY KEY,  -- 16 bytes (UUID)
    participants    TEXT NOT NULL,      -- JSON: ["<hex_peer_id>", ...]
    created_at      INTEGER NOT NULL,
    last_message_id BLOB               -- FK to messages (nullable for empty convos)
);

CREATE TABLE IF NOT EXISTS messages (
    message_id      BLOB PRIMARY KEY,  -- 16 bytes (UUID)
    conversation_id BLOB NOT NULL,
    sender_id       BLOB NOT NULL,     -- 20 bytes (PeerId)
    content_text    TEXT NOT NULL,
    timestamp       INTEGER NOT NULL,
    FOREIGN KEY (conversation_id) REFERENCES conversations(conversation_id)
);

CREATE TABLE IF NOT EXISTS message_delivery_states (
    message_id     BLOB NOT NULL,       -- 16 bytes
    peer_id        BLOB NOT NULL,       -- 20 bytes (target recipient)
    delivery_state INTEGER NOT NULL,    -- 0=PENDING,1=SENDING,2=SENT,3=DELIVERED,4=READ,5=FAILED,6=EXPIRED
    updated_at     INTEGER NOT NULL,
    PRIMARY KEY (message_id, peer_id),
    FOREIGN KEY (message_id) REFERENCES messages(message_id)
);

CREATE TABLE IF NOT EXISTS groups (
    group_id    BLOB PRIMARY KEY,      -- 16 bytes
    name        TEXT NOT NULL,
    owner_id    BLOB NOT NULL,         -- 20 bytes (PeerId)
    key_version INTEGER NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS group_members (
    group_id  BLOB NOT NULL,
    peer_id   BLOB NOT NULL,
    role      INTEGER NOT NULL,        -- 0=OWNER, 1=MEMBER
    joined_at INTEGER NOT NULL,
    PRIMARY KEY (group_id, peer_id),
    FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
);

CREATE TABLE IF NOT EXISTS group_keys (
    group_id   BLOB NOT NULL,
    version    INTEGER NOT NULL,
    key_bytes  BLOB NOT NULL,          -- 32 bytes
    created_at INTEGER NOT NULL,
    PRIMARY KEY (group_id, version),
    FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
);

CREATE TABLE IF NOT EXISTS file_transfers (
    transfer_id    BLOB PRIMARY KEY,     -- 16 bytes (UUID)
    peer_id        BLOB NOT NULL,        -- 20 bytes
    file_name      TEXT NOT NULL,
    file_size      INTEGER NOT NULL,     -- u64
    total_chunks   INTEGER NOT NULL,     -- u32
    chunk_bitfield BLOB NOT NULL,        -- Serialized ChunkBitfield
    sha256         TEXT NOT NULL,        -- Hex-encoded file hash
    direction      INTEGER NOT NULL,     -- 0=SEND, 1=RECEIVE
    status         INTEGER NOT NULL      -- 0=PENDING,1=ACTIVE,2=PAUSED,3=VERIFYING,4=COMPLETE,5=FAILED,6=ABORTED
);

CREATE TABLE IF NOT EXISTS offline_messages (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    peer_id    BLOB NOT NULL,          -- Target peer for deferred routing
    message_id BLOB NOT NULL,
    payload    BLOB NOT NULL,          -- Fully encoded MessageEnvelope
    stored_at  INTEGER NOT NULL,
    expires_at INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS dht_records (
    key_id              BLOB PRIMARY KEY, -- 20 bytes (PeerId or content hash)
    payload             BLOB NOT NULL,
    stored_at           INTEGER NOT NULL,
    expires_at          INTEGER NOT NULL,
    publisher_signature BLOB NOT NULL     -- 64 bytes (Ed25519 signature)
);

CREATE TABLE IF NOT EXISTS dht_quota_usage (
    peer_id     BLOB PRIMARY KEY,      -- Publisher PeerId
    bytes_used  INTEGER NOT NULL DEFAULT 0
);
