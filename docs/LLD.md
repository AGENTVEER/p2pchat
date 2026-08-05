# Complete Low-Level Design (LLD) Document
## Distributed Peer-to-Peer Chat Application (Modern C++23)

---

## 1. System Definition (HLD Boundary)

The **Distributed Peer-to-Peer Chat Application** is a decentralized C++23 system operating directly over TCP/UDP transport sockets. 

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                    Low-Level System Scope (HLD Box)                         │
│                                                                             │
│  ┌──────────────────────┐  ┌──────────────────────┐  ┌───────────────────┐  │
│  │   Application CLI    │  │  P2PNode Orchestrator│  │ MessageRouter     │  │
│  └──────────┬───────────┘  └──────────┬───────────┘  └─────────┬─────────┘  │
│             │                         │                        │            │
│             ▼                         ▼                        ▼            │
│  ┌──────────────────────┐  ┌──────────────────────┐  ┌───────────────────┐  │
│  │ GroupManager         │  │ FileTransferManager  │  │ DhtNode (Kademlia)│  │
│  └──────────┬───────────┘  └──────────┬───────────┘  └─────────┬─────────┘  │
│             │                         │                        │            │
│             ▼                         ▼                        ▼            │
│  ┌──────────────────────┐  ┌──────────────────────┐  ┌───────────────────┐  │
│  │ ConnectionManager    │  │ CryptoManager        │  │ Database (SQLite) │  │
│  └──────────────────────┘  └──────────────────────┘  └───────────────────┘  │
└─────────────────────────────────────────────────────────────────────────────┘
```

The system manages local cryptographic identity, Kademlia routing tables, interactive connectivity establishment (ICE/STUN), binary framed packet serialization, double-ratchet encrypted sessions, group membership key distribution, and 64 KB chunked file streaming.

---

## 2. Actors & Permissions Matrix

| Actor / Role | Node Type | Scope & Capabilities | Permissions & Constraints |
|---|---|---|---|
| **Regular Peer** | Standard Client | Initiates 1-on-1 chats, queries DHT, sends files, joins groups. | Full access to local data; cannot modify remote node state without E2EE signature. |
| **Group Admin** | Group Creator Peer | Creates group, adds/removes members, generates & rotates symmetric group keys. | Authoritative administrative power over group membership updates. |
| **Group Member** | Group Participant | Receives group ciphertext, decrypts using group key, posts group messages. | Read/write access within group; cannot add/remove members or trigger key rotation. |
| **Bootstrap Peer** | Network Entry Peer | Answers `PING` and `FIND_NODE` RPCs to introduce new nodes to the network graph. | Zero elevated privilege; operates as a standard Kademlia DHT routing node. |

---

## 3. Functional Requirements (Use Cases)

```
                       ┌───────────────────────────────┐
                       │   System Use Cases (UC)       │
                       └───────────────┬───────────────┘
                                       │
      ┌──────────────────┬─────────────┼─────────────┬──────────────────┐
      ▼                  ▼             ▼             ▼                  ▼
┌───────────┐      ┌───────────┐ ┌───────────┐ ┌───────────┐      ┌───────────┐
│   UC-1    │      │   UC-2    │ │   UC-3    │ │   UC-4    │      │   UC-5    │
│ Identity  │      │ Kademlia  │ │ Direct 1:1│ │ Group Chat│      │ Chunked   │
│ Discovery │      │ Lookup    │ │ E2EE Msg  │ │ Key Rotate│      │ File Xfer │
└───────────┘      └───────────┘ └───────────┘ └───────────┘      └───────────┘
```

- **UC-1 (Identity & Endpoint Discovery)**: Peer loads Ed25519 identity seed, computes 160-bit `NodeId`, queries STUN server via UDP to obtain server-reflexive IP:Port (`XOR-MAPPED-ADDRESS`), and binds local TCP socket.
- **UC-2 (Kademlia Routing & Lookup)**: Peer sends iterative `FIND_NODE` RPCs to discover closest $K=20$ nodes surrounding a target `NodeId`.
- **UC-3 (Direct E2EE Private Chat)**: Peer establishes TCP connection, performs ephemeral `X25519` ECDH key exchange, derives session keys via `HKDF-SHA256`, and transmits `AES-256-GCM` encrypted messages.
- **UC-4 (Group Chat Management & Key Rotation)**: Group Admin creates a group, generates a symmetric AES-256 group key, distributes it encrypted to members, and rotates the group key whenever a member is evicted.
- **UC-5 (Chunked File Transfer)**: Peer splits large files into 64 KB chunks, encrypts each with a per-file key, streams chunks in parallel, and verifies integrity using SHA-256 digests.

---

## 4. Code-Level Non-Functional Requirements (NFRs)

- **Concurrency & Thread Safety**: Socket I/O must be serialized using `boost::asio::strand`. Shared resources (e.g. `RoutingTable`, `Database`) must use `std::shared_mutex` read-write locks.
- **Lock-Free Monotonic Nonce Counters**: Encryption nonces use `std::atomic<uint64_t>` counter increments to prevent race conditions during parallel sends.
- **Zero Memory Leaks & RAII**: All dynamic allocations are managed via C++23 smart pointers (`std::unique_ptr`, `std::shared_ptr`). Zero naked `new`/`delete`.
- **Async Non-Blocking Safety**: Network coroutines (`boost::asio::awaitable<T>`) must execute without blocking the main event loop thread.

---

## 5. Constraints & Scope Boundaries

### In-Scope Features
- 1-on-1 E2EE Private Messaging with delivery ACKs and read receipts.
- Kademlia DHT node discovery and key-value store (`STORE` / `FIND_VALUE`).
- STUN public IP discovery (RFC 5389) and UDP hole punching.
- Group creation, key distribution, and automated key rotation.
- 64 KB chunked file transfer with progress callbacks and SHA-256 verification.
- Local persistence using SQLite3 in WAL mode.

### Out-of-Scope Boundaries (Scoped Down)
- Centralized push notification servers (Apple APNS / Google FCM).
- Real-time WebRTC audio/video call streaming.
- Centralized user lookup directory (usernames are cryptographic IDs).

---

## 6. Identification of Core Entities (Noun / Verb Technique)

### 6.1 Noun Extraction (Classes & Data Attributes)
- **NodeId**: 160-bit byte array representing a peer's identity hash.
- **IdentityKeyPair**: Pair of Ed25519 public (32B) and secret (64B) key arrays.
- **SessionKeys**: Pair of AES-256 send/recv keys, session ID, and monotonic sequence counters.
- **FrameHeader**: 8-byte framing struct (`length`, `flags`, `version`, `reserved`).
- **KBucket**: Array of up to $K=20$ `NodeInfo` entries, LRS queue, and replacement cache.
- **RoutingTable**: 160 `KBucket` instances indexed by XOR logarithmic distance.
- **ChatMessage**: Text payload, message UUID, recipient ID, ciphertext, nonce, and delivery status.
- **GroupInfo**: Group ID, name, member NodeID list, admin ID, and AES-256 group key.
- **FileTransferRecord**: Transfer UUID, filename, size, chunk count, completed chunks, SHA-256 digest.

### 6.2 Verb Extraction (Methods & Interfaces)
- `NodeId::operator^()` $\rightarrow$ Compute XOR distance metric.
- `CryptoManager::encrypt_raw()` / `decrypt_raw()` $\rightarrow$ AES-256-GCM encryption/decryption.
- `Connection::send()` / `read_frame()` $\rightarrow$ Async framed transmission over TCP.
- `DhtNode::iterative_lookup()` $\rightarrow$ Execute parallel Kademlia RPC searches.
- `NatTraversal::gather_candidates()` $\rightarrow$ Query STUN server and collect ICE endpoints.
- `MessageRouter::send_private()` $\rightarrow$ Encrypt, record, and transmit 1-on-1 message.
- `GroupManager::rotate_key()` $\rightarrow$ Re-key group chat and distribute to valid members.
- `FileTransferManager::send_file()` $\rightarrow$ Read, chunk, encrypt, and stream file data.

---

## 7. Object-Oriented Principles (SOLID) & GoF Design Patterns

### 7.1 SOLID Principles Application

```
   ┌────────────────────────────────────────────────────────────────────────┐
   │                       SOLID Implementation Strategy                    │
   │                                                                        │
   │  ┌────────────────────────┐  ┌────────────────────────┐  ┌──────────┐  │
   │  │ Single Responsibility  │  │   Open / Closed (OCP)  │  │ Interface│  │
   │  │        (SRP)           │  │   Strategy Extensions  │  │Segregation│  │
   │  └────────────────────────┘  └────────────────────────┘  └──────────┘  │
   └────────────────────────────────────────────────────────────────────────┘
```

1. **Single Responsibility Principle (SRP)**:
   - `CryptoManager` handles *only* cryptographic operations.
   - `ConnectionManager` handles *only* TCP connection lifecycle and handshakes.
   - `Database` handles *only* SQLite disk queries.
2. **Open / Closed Principle (OCP)**:
   - Message dispatching in `MessageRouter` uses Protobuf `oneof` payloads; new payload types can be added to `.proto` without mutating connection framing logic.
3. **Liskov Substitution Principle (LSP)**:
   - All async network handlers implement standard `boost::asio::awaitable<void>` coroutine signatures, allowing seamless substitution of connection handlers.
4. **Interface Segregation Principle (ISP)**:
   - Dedicated callback interfaces (`OnPrivateMessage`, `OnGroupMessage`, `ProgressCallback`) prevent UI components from depending on unused network mechanisms.
5. **Dependency Injection (DIP)**:
   - Subsystem classes (`MessageRouter`, `DhtNode`, `GroupManager`) accept dependencies (`ConnectionManager&`, `CryptoManager&`, `Database&`) via constructor injection rather than instantiating global instances.

---

### 7.2 Classic Gang of Four (GoF) Design Patterns

| GoF Pattern Category | Design Pattern | Component Application | Rationale & Benefit |
|---|---|---|---|
| **Creational** | **Factory Method** | `Connection::make_outbound()` & `NodeId::random()` | Encapsulates complex socket initialization, strand binding, and CSPRNG buffer generation. |
| **Creational** | **Façade** | `p2p::P2PNode` | Exposes a simplified high-level interface (`send_message`, `create_group`) hiding 9 underlying sub-components. |
| **Structural** | **Adapter Pattern** | `CryptoManager` | Wraps raw C APIs (`libsodium` and `OpenSSL 3.0`) into C++23 strongly-typed RAII methods using `std::span` and `std::array`. |
| **Behavioral** | **Strategy Pattern** | `NatTraversal::CandidatePair` | Swappable priority calculation strategies per candidate type (`Host`, `Srflx`, `Relay`) per RFC 5245. |
| **Behavioral** | **Observer Pattern** | `MessageRouter` & `FileTransferManager` | Event callbacks (`on_private_message`, `on_progress`) decouple application logic from network events. |

---

## 8. UML Class Diagram

```mermaid
classDiagram
    class P2PNode {
        -Config cfg_
        -NodeId self_id_
        -IdentityKeyPair identity_
        -unique_ptr~CryptoManager~ crypto_
        -unique_ptr~ConnectionManager~ conns_
        -unique_ptr~DhtNode~ dht_
        -unique_ptr~Database~ db_
        -unique_ptr~MessageRouter~ router_
        +init()
        +start()
        +stop()
        +send_message(recipient_hex, text) string
        +create_group(name, members) string
        +send_file(recipient_hex, path) string
    }

    class CryptoManager {
        +generate_identity() IdentityKeyPair
        +sign(data, sec_key) Ed25519Sig
        +verify(data, sig, pub_key) bool
        +generate_ephemeral() EphemeralKeyPair
        +derive_session_keys(...) SessionKeys
        +encrypt_raw(plaintext, key) EncryptedPayload
        +decrypt_raw(payload, key) optional~Bytes~
        +node_id_from_pubkey(pk) NodeId
    }

    class ConnectionManager {
        -unordered_map~NodeId, ConnectionPtr~ connections_
        +start_accept(port) awaitable~void~
        +dial(peer, identity) awaitable~ConnectionPtr~
        +send_to(peer_id, msg) bool
        +broadcast(msg, exclude_id)
    }

    class Connection {
        -TcpSocket socket_
        -Strand strand_
        -NodeId remote_id_
        -SessionKeys session_keys_
        +send(message)
        +run() awaitable~void~
        -read_frame() awaitable~Bytes~
        -write_frame(payload) awaitable~void~
    }

    class DhtNode {
        -RoutingTable routing_table_
        -unordered_map~string, StoredValue~ store_
        +bootstrap(nodes) awaitable~bool~
        +find_node(target) awaitable~vector~NodeInfo~~
        +find_value(key) awaitable~LookupResult~
        +store(key, value, ttl) awaitable~bool~
    }

    class RoutingTable {
        -NodeId self_id_
        -array~KBucket, 160~ buckets_
        +add_node(node) bool
        +find_closest(target, count) vector~NodeInfo~
    }

    class KBucket {
        -deque~BucketEntry~ entries_
        -deque~BucketEntry~ replacements_
        +add(node) bool
        +get_lrs() optional~NodeInfo~
    }

    class MessageRouter {
        -vector~OutboundMessage~ retry_queue_
        -unordered_set~string~ seen_ids_
        +send_private(recipient, pk, text) awaitable~string~
        +send_group(group_id, text) awaitable~string~
        +dispatch_inbound(from, raw)
    }

    class Database {
        -sqlite3* db_
        +save_identity(id)
        +upsert_peer(peer)
        +insert_message(rec)
        +save_group(grp)
        +save_transfer(rec)
    }

    P2PNode *-- CryptoManager
    P2PNode *-- ConnectionManager
    P2PNode *-- DhtNode
    P2PNode *-- MessageRouter
    P2PNode *-- Database
    ConnectionManager "1" *-- "*" Connection
    DhtNode *-- RoutingTable
    RoutingTable "160" *-- KBucket
```

---

## 9. Sequence Diagrams for Core Use Cases

### 9.1 Ephemeral Session Handshake & Key Derivation Sequence

```mermaid
sequenceDiagram
    autonumber
    participant AliceConn as Connection (Alice)
    participant Crypto as CryptoManager
    participant BobConn as Connection (Bob)

    Note over AliceConn: Generate Ephemeral X25519 (eA_sec, eA_pub)<br/>Generate Nonce nA (24B)
    AliceConn->>BobConn: Envelope(HandshakeRequest: ed25519_pub_A, eA_pub, nA)
    
    Note over BobConn: Generate Ephemeral X25519 (eB_sec, eB_pub)<br/>Generate Nonce nB (24B)
    BobConn->>Crypto: derive_session_keys(eB_sec, eA_pub, is_initiator=false, nA, nB)
    Crypto-->>BobConn: SessionKeys (send_key_B, recv_key_B)
    
    BobConn-->>AliceConn: Envelope(HandshakeResponse: ed25519_pub_B, eB_pub, nB, Accepted=true)
    
    AliceConn->>Crypto: derive_session_keys(eA_sec, eB_pub, is_initiator=true, nA, nB)
    Crypto-->>AliceConn: SessionKeys (send_key_A, recv_key_A)

    Note over AliceConn,BobConn: E2EE AES-256-GCM Channel Established!
```

---

### 9.2 Group Key Rotation & Eviction Sequence

```mermaid
sequenceDiagram
    autonumber
    participant Admin as Group Admin (Peer A)
    participant GroupMgr as GroupManager
    participant DB as Database
    participant Member as Group Member (Peer B)

    Admin->>GroupMgr: remove_member(group_id, Evicted_NodeID)
    Note over GroupMgr: Remove Evicted_NodeID from Member List
    GroupMgr->>DB: remove_group_member(group_id, Evicted_NodeID)

    Note over GroupMgr: Trigger Key Rotation! Generate New AES-256 Group Key
    GroupMgr->>DB: update_group_key(group_id, New_Group_Key)

    loop For each Remaining Member (Peer B)
        Note over GroupMgr: Encrypt New_Group_Key to Member Public Key
        GroupMgr->>Member: Envelope(GroupMembershipUpdate: KEY_ROTATED, Encrypted_New_Key)
        Note over Member: Decrypt & Update Local Group Key in DB
    end
```

---

## 10. Concurrency, Memory Models, & Core Algorithms

### 10.1 Memory Model & Thread Safety Architecture
- **Zero Naked Mutexes in Hot Paths**: Network connections run inside dedicated `boost::asio::strand` contexts. Handlers posted to a strand execute sequentially, eliminating data races on connection buffers.
- **Read-Write Lock Strategy**: The Kademlia `RoutingTable` and SQLite `Database` wrapper utilize `std::shared_mutex`. Lookups (`find_closest`, `load_messages`) acquire non-blocking `std::shared_lock` read locks. Updates (`add_node`, `insert_message`) acquire exclusive `std::unique_lock` write locks.

```cpp
// Example: Thread-safe read/write lock in RoutingTable
std::vector<NodeInfo> RoutingTable::find_closest(const NodeId& target, int count) const {
    std::shared_lock lock{mutex_}; // Non-blocking concurrent read lock
    // ... search logic ...
    return candidates;
}

bool RoutingTable::add_node(const NodeInfo& node) {
    std::unique_lock lock{mutex_}; // Exclusive write lock
    // ... bucket insertion & split logic ...
    return added;
}
```

---

### 10.2 Lock-Free Monotonic Nonce Generation

To ensure AES-256-GCM nonces are never re-used across concurrent operations:

```cpp
AesNonce CryptoManager::make_nonce(uint64_t counter) const noexcept {
    AesNonce n{};
    // Encode 64-bit monotonic counter into 12-byte nonce array
    for (int i = 0; i < 8; ++i) {
        n[static_cast<std::size_t>(4 + i)] = static_cast<uint8_t>(counter >> (8 * i));
    }
    return n;
}

EncryptedPayload CryptoManager::encrypt(ByteSpan plaintext, SessionKeys& session, ByteSpan ad) const {
    // Atomically increment send nonce counter
    uint64_t counter = ++session.send_nonce_counter; // Monotonic sequence
    AesNonce nonce = make_nonce(counter);
    // ... execute AES-256-GCM encryption ...
    return { std::move(ciphertext), nonce };
}
```

---

### 10.3 Core Algorithm 1: Kademlia XOR Distance & Bit Counting Algorithm

```cpp
// 160-bit XOR Metric Distance
NodeId NodeId::operator^(const NodeId& rhs) const noexcept {
    NodeId result;
    for (std::size_t i = 0; i < SIZE; ++i) {
        result.data[i] = data[i] ^ rhs.data[i];
    }
    return result;
}

// Leading Zeros Bit Counting for K-Bucket Indexing
int NodeId::leading_zeros() const noexcept {
    for (std::size_t i = 0; i < SIZE; ++i) {
        if (data[i] != 0) {
            uint8_t b = data[i];
            int lz = 0;
            while ((b & 0x80) == 0) {
                b <<= 1;
                ++lz;
            }
            return static_cast<int>(i * 8 + lz);
        }
    }
    return static_cast<int>(SIZE * 8); // All zeros
}
```

---

### 10.4 Core Algorithm 2: Parallel 64 KB Chunk Verification Algorithm

```cpp
Bytes FileTransferManager::hash_chunk(ByteSpan data) const {
    return crypto_.sha256(data);
}

awaitable<void> FileTransferManager::finalize_inbound(std::shared_ptr<InboundTransfer> rx) {
    // Re-hash full assembled file on disk
    Bytes file_hash = hash_file(rx->local_path);
    
    if (file_hash == rx->sha256_hash) {
        rx->state = TransferState::Completed;
        logger_->info("File {} successfully received and verified!", rx->filename);
    } else {
        rx->state = TransferState::Failed;
        logger_->error("File {} failed SHA-256 hash verification! Deleting corrupted file.", rx->filename);
        std::filesystem::remove(rx->local_path);
    }
    db_.update_transfer_progress(rx->transfer_id, rx->total_chunks, static_cast<uint8_t>(rx->state));
    co_return;
}
```

---

### 10.5 Memory Safety & Smart Pointer Lifecycle Management

```cpp
// Explicit Smart Pointer Ownership Strategy
std::unique_ptr<crypto::CryptoManager>       crypto_;  // Exclusive ownership by P2PNode
std::unique_ptr<transport::ConnectionManager> conns_;   // Exclusive ownership by P2PNode
std::shared_ptr<Connection>                  conn_ptr; // Shared ownership between ConnectionManager & Asio coroutine tasks
```

- **Zero Naked Mutexes or Pointers**: Automatic clean-up of network sockets, database handles (`sqlite3_stmt`), and cryptographic buffers upon scope exit (RAII).
- **Coroutine Lifetime Safety**: Asio async operations capture `std::enable_shared_from_this<Connection>` (`shared_from_this()`) to ensure the connection instance remains alive while asynchronous I/O operations are in-flight.
