# P2P Chat Application — Database Schema (v7)

> SQLite persistence layer aligned with ClassDiagram v7. All `bytes16`, `bytes20`, `bytes32` values are stored as `BLOB`. Timestamps are `INTEGER` (Unix Epoch MS). All repositories acquire connections from `DatabaseConnectionPool`.

---

## 1. Identity & Profile
```sql
-- SqliteIdentityRepository
CREATE TABLE identities (
    peer_id    BLOB PRIMARY KEY,     -- 20 bytes (PeerId)
    public_key BLOB NOT NULL,        -- 32 bytes (Ed25519)
    private_key BLOB NOT NULL        -- 32 bytes (encrypted at rest)
);

-- SqliteProfileRepository
CREATE TABLE profile (
    id    INTEGER PRIMARY KEY CHECK (id = 1), -- Singleton row
    alias TEXT NOT NULL
);
```

---

## 2. Peer Management
```sql
-- SqlitePeerRepository
CREATE TABLE peers (
    peer_id    BLOB PRIMARY KEY,     -- 20 bytes
    public_key BLOB NOT NULL,        -- 32 bytes
    alias      TEXT,
    endpoints  TEXT,                  -- JSON: [{"address":"...","port":4000,"transport":"TCP"}]
    last_seen  INTEGER NOT NULL,     -- Epoch ms
    fail_count INTEGER DEFAULT 0
);

CREATE INDEX idx_peers_last_seen ON peers(last_seen);
CREATE INDEX idx_peers_fail_count ON peers(fail_count);
```

---

## 3. Messaging & Conversations
```sql
-- SqliteConversationRepository
CREATE TABLE conversations (
    conversation_id BLOB PRIMARY KEY,  -- 16 bytes (UUID)
    participants    TEXT NOT NULL,      -- JSON: ["<hex_peer_id>", ...]
    created_at      INTEGER NOT NULL,
    last_message_id BLOB               -- FK to messages (nullable for empty convos)
);

-- SqliteMessageRepository
CREATE TABLE messages (
    message_id      BLOB PRIMARY KEY,  -- 16 bytes (UUID)
    conversation_id BLOB NOT NULL,
    sender_id       BLOB NOT NULL,     -- 20 bytes (PeerId)
    content_text    TEXT NOT NULL,
    timestamp       INTEGER NOT NULL,
    FOREIGN KEY (conversation_id) REFERENCES conversations(conversation_id)
);

CREATE INDEX idx_messages_conversation ON messages(conversation_id, timestamp DESC);

-- Per-peer delivery state tracking (v7: supports group chat multi-peer ACKs)
CREATE TABLE message_delivery_states (
    message_id     BLOB NOT NULL,       -- 16 bytes
    peer_id        BLOB NOT NULL,       -- 20 bytes (target recipient)
    delivery_state INTEGER NOT NULL,    -- 0=PENDING,1=SENDING,2=SENT,3=DELIVERED,4=READ,5=FAILED,6=EXPIRED
    updated_at     INTEGER NOT NULL,
    PRIMARY KEY (message_id, peer_id),
    FOREIGN KEY (message_id) REFERENCES messages(message_id)
);

CREATE INDEX idx_delivery_state ON message_delivery_states(delivery_state);
```

---

## 4. Group Chat
```sql
-- SqliteGroupRepository
CREATE TABLE groups (
    group_id    BLOB PRIMARY KEY,      -- 16 bytes
    name        TEXT NOT NULL,
    owner_id    BLOB NOT NULL,         -- 20 bytes (PeerId)
    key_version INTEGER NOT NULL DEFAULT 1
);

CREATE TABLE group_members (
    group_id  BLOB NOT NULL,
    peer_id   BLOB NOT NULL,
    role      INTEGER NOT NULL,        -- 0=OWNER, 1=MEMBER
    joined_at INTEGER NOT NULL,
    PRIMARY KEY (group_id, peer_id),
    FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
);

-- SqliteGroupKeyRepository
CREATE TABLE group_keys (
    group_id   BLOB NOT NULL,
    version    INTEGER NOT NULL,
    key_bytes  BLOB NOT NULL,          -- 32 bytes (AES-256 symmetric key)
    created_at INTEGER NOT NULL,
    PRIMARY KEY (group_id, version),
    FOREIGN KEY (group_id) REFERENCES groups(group_id) ON DELETE CASCADE
);
```

---

## 5. File Transfers
```sql
-- SqliteFileTransferRepository (v7: bitfield replaces chunksDone integer)
CREATE TABLE file_transfers (
    transfer_id  BLOB PRIMARY KEY,     -- 16 bytes (UUID)
    peer_id      BLOB NOT NULL,        -- 20 bytes
    file_name    TEXT NOT NULL,
    file_size    INTEGER NOT NULL,     -- u64
    total_chunks INTEGER NOT NULL,     -- u32
    chunk_bitfield BLOB NOT NULL,      -- Serialized ChunkBitfield (ceil(totalChunks/8) bytes)
    sha256       TEXT NOT NULL,        -- Hex-encoded file hash
    direction    INTEGER NOT NULL,     -- 0=SEND, 1=RECEIVE
    status       INTEGER NOT NULL      -- 0=PENDING,1=ACTIVE,2=PAUSED,3=VERIFYING,4=COMPLETE,5=FAILED,6=ABORTED
);

CREATE INDEX idx_transfers_status ON file_transfers(status);
CREATE INDEX idx_transfers_peer   ON file_transfers(peer_id);
```

---

## 6. Delivery & Offline Store
```sql
-- SqliteOfflineMessageStore
CREATE TABLE offline_messages (
    id         INTEGER PRIMARY KEY AUTOINCREMENT,
    peer_id    BLOB NOT NULL,          -- Target peer for deferred routing
    message_id BLOB NOT NULL,
    payload    BLOB NOT NULL,          -- Fully encoded MessageEnvelope (wire-ready)
    stored_at  INTEGER NOT NULL,
    expires_at INTEGER NOT NULL
);

CREATE INDEX idx_offline_peer   ON offline_messages(peer_id);
CREATE INDEX idx_offline_expiry ON offline_messages(expires_at);
```

---

## 7. DHT Storage (Optional — persistent across restarts)
```sql
CREATE TABLE dht_records (
    key_id              BLOB PRIMARY KEY, -- 20 bytes (PeerId or content hash)
    payload             BLOB NOT NULL,
    stored_at           INTEGER NOT NULL,
    expires_at          INTEGER NOT NULL,
    publisher_signature BLOB NOT NULL     -- 64 bytes (Ed25519 signature)
);

CREATE INDEX idx_dht_expiry ON dht_records(expires_at);

-- StorageQuotaManager tracking (v7: per-peer quota enforcement)
CREATE TABLE dht_quota_usage (
    peer_id     BLOB PRIMARY KEY,      -- Publisher PeerId
    bytes_used  INTEGER NOT NULL DEFAULT 0
);
```

---

## Schema Migration

```sql
-- Applied by DatabaseConnectionPool.applySchema() on first boot
PRAGMA journal_mode = WAL;            -- Write-Ahead Logging for concurrent read access
PRAGMA busy_timeout = 5000;           -- 5s retry window before SQLITE_BUSY
PRAGMA foreign_keys = ON;
PRAGMA synchronous = NORMAL;          -- Balance between safety and performance
```
