# Comprehensive Component Manual

This manual provides detailed reference documentation for every single component module in the system.

---

## Component Index

1. [Common Types (`p2p::NodeId`, `p2p::Endpoint`)](#1-common-types)
2. [Configuration (`p2p::Config`)](#2-configuration)
3. [Thread Pool (`p2p::ThreadPool`)](#3-thread-pool)
4. [Logger (`p2p::log`)](#4-logger)
5. [Network I/O Pool (`p2p::network::IoContextPool`)](#5-network-io-pool)
6. [Transport Connection (`p2p::transport::Connection`)](#6-transport-connection)
7. [Connection Manager (`p2p::transport::ConnectionManager`)](#7-connection-manager)
8. [Cryptography Manager (`p2p::crypto::CryptoManager`)](#8-cryptography-manager)
9. [K-Bucket (`p2p::dht::KBucket`)](#9-k-bucket)
10. [Routing Table (`p2p::dht::RoutingTable`)](#10-routing-table)
11. [DHT Node (`p2p::dht::DhtNode`)](#11-dht-node)
12. [STUN Client (`p2p::nat::StunClient`)](#12-stun-client)
13. [NAT Traversal (`p2p::nat::NatTraversal`)](#13-nat-traversal)
14. [Storage Database (`p2p::storage::Database`)](#14-storage-database)
15. [Message Router (`p2p::chat::MessageRouter`)](#15-message-router)
16. [Group Manager (`p2p::chat::GroupManager`)](#16-group-manager)
17. [File Transfer Manager (`p2p::chat::FileTransferManager`)](#17-file-transfer-manager)
18. [P2P Node Orchestrator (`p2p::P2PNode`)](#18-p2p-node-orchestrator)
19. [Interactive CLI (`main.cpp`)](#19-interactive-cli)

---

## 1. Common Types

- **Header**: [`include/common/types.hpp`](file:///d:/p2p_chat/include/common/types.hpp)
- **Source**: [`src/common/types.cpp`](file:///d:/p2p_chat/src/common/types.cpp)

### `p2p::NodeId`
Represents a 160-bit (20-byte) Kademlia node identifier.

#### Methods
- `to_hex() const -> std::string`: Encodes the 20-byte ID into a 40-character lowercase hex string.
- `from_hex(std::string_view hex) -> NodeId`: Decodes a 40-character hex string into a `NodeId`.
- `random() -> NodeId`: Generates a cryptographically secure random `NodeId`.
- `operator^(const NodeId& rhs) const -> NodeId`: Computes bitwise XOR distance to another ID.
- `leading_zeros() const -> int`: Returns the count of leading zero bits in the XOR distance.

---

## 2. Configuration

- **Header**: [`include/common/config.hpp`](file:///d:/p2p_chat/include/common/config.hpp)
- **Source**: [`src/common/config.cpp`](file:///d:/p2p_chat/src/common/config.cpp)

### `p2p::Config`
Parses and stores JSON configuration settings.

#### Fields
- `node_alias`: Human-readable alias for local peer.
- `tcp_port` / `udp_port`: Network binding ports (default `9000` / `9001`).
- `bootstrap_nodes`: Array of `{ host, port }` objects used during bootstrap.
- `stun_server`: STUN server hostname (default `stun.l.google.com`).
- `db_filename`: SQLite3 database file path (default `p2p_chat.db`).

#### Static Methods
- `load(const std::string& path) -> Config`: Loads configuration from JSON file.
- `make_default() -> Config`: Returns default `Config` object.

---

## 3. Thread Pool

- **Header**: [`include/common/thread_pool.hpp`](file:///d:/p2p_chat/include/common/thread_pool.hpp)
- **Source**: [`src/common/thread_pool.cpp`](file:///d:/p2p_chat/src/common/thread_pool.cpp)

### `p2p::ThreadPool`
Fixed-size worker thread pool for offloading CPU-intensive or blocking operations.

#### Methods
- `submit(F&& f, Args&&... args) -> std::future<ReturnType>`: Submits callable task and returns a `std::future`.
- `post(Task t)`: Fire-and-forget task submission.
- `stop()`: Waits for pending tasks and terminates worker threads.

---

## 4. Logger

- **Header**: [`include/common/logger.hpp`](file:///d:/p2p_chat/include/common/logger.hpp)
- **Source**: [`src/common/logger.cpp`](file:///d:/p2p_chat/src/common/logger.cpp)

### `p2p::log` Namespace
Initializes `spdlog` sinks (colored stdout + rotating file) and caches named child loggers.

#### Functions
- `init(log_file, console_level, file_level)`: One-time logger initialization.
- `get(name) -> std::shared_ptr<spdlog::logger>`: Retrieves or creates a named child logger.

---

## 5. Network I/O Pool

- **Header**: [`include/network/io_context_pool.hpp`](file:///d:/p2p_chat/include/network/io_context_pool.hpp)
- **Source**: [`src/network/io_context_pool.cpp`](file:///d:/p2p_chat/src/network/io_context_pool.cpp)

### `p2p::network::IoContextPool`
Manages a pool of `boost::asio::io_context` worker threads.

#### Methods
- `run()`: Starts background worker threads calling `io_context::run()`.
- `stop()`: Signals all contexts to stop and joins threads.
- `next_context() -> io_context&`: Returns next context in round-robin sequence.
- `make_strand() -> strand<executor_type>`: Returns a strand created on the next context.

---

## 6. Transport Connection

- **Header**: [`include/transport/connection.hpp`](file:///d:/p2p_chat/include/transport/connection.hpp)
- **Source**: [`src/transport/connection.cpp`](file:///d:/p2p_chat/src/transport/connection.cpp)

### `p2p::transport::Connection`
Encapsulates an active async TCP socket with length-prefixed binary framing, zlib compression, heartbeat loops, and strand-serialized sending.

#### Methods
- `connect(const Endpoint& remote, max_retries) -> awaitable<bool>`: Async connect with backoff.
- `send(Bytes message)`: Thread-safe non-blocking frame send.
- `run() -> awaitable<void>`: Asynchronous read loop coroutine driving frame parsing.
- `disconnect(reason)`: Gracefully closes socket and cancels timers.

---

## 7. Connection Manager

- **Header**: [`include/transport/connection_manager.hpp`](file:///d:/p2p_chat/include/transport/connection_manager.hpp)
- **Source**: [`src/transport/connection_manager.cpp`](file:///d:/p2p_chat/src/transport/connection_manager.cpp)

### `p2p::transport::ConnectionManager`
Manages active TCP connections, handles inbound server accept loops, and executes client/server handshakes.

#### Methods
- `start_accept(uint16_t port) -> awaitable<void>`: Starts TCP acceptor coroutine.
- `dial(const NodeInfo& peer, local_identity) -> awaitable<ConnectionPtr>`: Connects and executes handshake.
- `send_to(const NodeId& peer_id, Bytes msg) -> bool`: Sends frame to specific peer.
- `broadcast(Bytes msg, exclude_id)`: Broadcasts frame to all connected peers.

---

## 8. Cryptography Manager

- **Header**: [`include/crypto/crypto_manager.hpp`](file:///d:/p2p_chat/include/crypto/crypto_manager.hpp)
- **Source**: [`src/crypto/crypto_manager.cpp`](file:///d:/p2p_chat/src/crypto/crypto_manager.cpp)

### `p2p::crypto::CryptoManager`
Façade over `libsodium` and `OpenSSL 3.0`.

#### Methods
- `generate_identity() -> IdentityKeyPair`: Generates Ed25519 seed & keypair.
- `sign(data, sec_key) -> Ed25519Sig`: Signs byte buffer.
- `verify(data, sig, pub_key) -> bool`: Verifies signature.
- `generate_ephemeral() -> EphemeralKeyPair`: Generates X25519 ECDH keypair.
- `derive_session_keys(...) -> SessionKeys`: Derives send/recv AES-256 keys via HKDF-SHA256.
- `encrypt(plaintext, session) -> EncryptedPayload`: AES-256-GCM encryption with monotonic nonce.
- `decrypt(payload, session) -> optional<Bytes>`: AES-256-GCM decryption with replay check.
- `sha256(data) -> Bytes`: Computes SHA-256 digest.

---

## 9. K-Bucket

- **Header**: [`include/dht/kbucket.hpp`](file:///d:/p2p_chat/include/dht/kbucket.hpp)
- **Source**: [`src/dht/kbucket.cpp`](file:///d:/p2p_chat/src/dht/kbucket.cpp)

### `p2p::dht::KBucket`
Stores up to $K=20$ `NodeInfo` contacts, maintaining least-recently seen ordering and replacement cache.

#### Methods
- `add(const NodeInfo& node) -> bool`: Adds or updates contact.
- `remove(const NodeId& id)`: Removes contact.
- `get_lrs() -> optional<NodeInfo>`: Returns least-recently seen contact for eviction check.
- `promote_replacement() -> optional<NodeInfo>`: Promotes cached candidate.

---

## 10. Routing Table

- **Header**: [`include/dht/routing_table.hpp`](file:///d:/p2p_chat/include/dht/routing_table.hpp)
- **Source**: [`src/dht/routing_table.cpp`](file:///d:/p2p_chat/src/dht/routing_table.cpp)

### `p2p::dht::RoutingTable`
Maintains 160 `KBucket` instances protected by `std::shared_mutex`.

#### Methods
- `add_node(const NodeInfo& node) -> bool`: Adds contact to appropriate bucket.
- `find_closest(const NodeId& target, count) -> vector<NodeInfo>`: Returns up to `count` nodes sorted by XOR distance.
- `stale_bucket_targets(age) -> vector<NodeId>`: Identifies stale buckets requiring refresh.

---

## 11. DHT Node

- **Header**: [`include/dht/dht_node.hpp`](file:///d:/p2p_chat/include/dht/dht_node.hpp)
- **Source**: [`src/dht/dht_node.cpp`](file:///d:/p2p_chat/src/dht/dht_node.cpp)

### `p2p::dht::DhtNode`
Full Kademlia DHT node implementing iterative lookup, RPC handlers (`PING`, `FIND_NODE`, `FIND_VALUE`, `STORE`), replication, and bucket refresh loops.

#### Methods
- `bootstrap(bootstrap_nodes) -> awaitable<bool>`: Performs initial network join.
- `find_node(const NodeId& target) -> awaitable<vector<NodeInfo>>`: Runs iterative lookup.
- `find_value(ByteSpan key) -> awaitable<LookupResult>`: Retrieves stored value.
- `store(key, value, ttl) -> awaitable<bool>`: Replicates value across $K$ nearest nodes.

---

## 12. STUN Client

- **Header**: [`include/nat/stun_client.hpp`](file:///d:/p2p_chat/include/nat/stun_client.hpp)
- **Source**: [`src/nat/stun_client.cpp`](file:///d:/p2p_chat/src/nat/stun_client.cpp)

### `p2p::nat::StunClient`
RFC 5389 compliant STUN client.

#### Methods
- `discover() -> awaitable<optional<MappedAddress>>`: Sends STUN Binding Request and parses `XOR-MAPPED-ADDRESS`.
- `detect_symmetric_nat(server2_host, server2_port) -> awaitable<bool>`: Compares mapped ports across two servers.

---

## 13. NAT Traversal

- **Header**: [`include/nat/nat_traversal.hpp`](file:///d:/p2p_chat/include/nat/nat_traversal.hpp)
- **Source**: [`src/nat/nat_traversal.cpp`](file:///d:/p2p_chat/src/nat/nat_traversal.cpp)

### `p2p::nat::NatTraversal`
ICE-inspired candidate gathering and UDP hole punching.

#### Methods
- `gather_candidates() -> awaitable<vector<IceCandidate>>`: Gathers host and srflx candidates.
- `establish(local, remote, is_controlling) -> awaitable<TraversalResult>`: Runs candidate pairing and UDP hole punch.
- `start_keepalive(path)`: Starts UDP keepalive timer on active path.

---

## 14. Storage Database

- **Header**: [`include/storage/database.hpp`](file:///d:/p2p_chat/include/storage/database.hpp)
- **Source**: [`src/storage/database.cpp`](file:///d:/p2p_chat/src/storage/database.cpp)

### `p2p::storage::Database`
SQLite3 persistent database executing in WAL journal mode.

#### Methods
- `save_identity(id)` / `load_identity() -> optional<StoredIdentity>`: Identity persistence.
- `upsert_peer(peer)` / `load_peers(limit)`: Peer routing cache persistence.
- `insert_message(rec)` / `load_messages(conv_id, limit, offset)`: Encrypted message store.
- `save_group(grp)` / `load_groups()`: Group chat configuration store.
- `save_transfer(rec)` / `update_transfer_progress(...)`: File transfer progress tracking.

---

## 15. Message Router

- **Header**: [`include/chat/message_router.hpp`](file:///d:/p2p_chat/include/chat/message_router.hpp)
- **Source**: [`src/chat/message_router.cpp`](file:///d:/p2p_chat/src/chat/message_router.cpp)

### `p2p::chat::MessageRouter`
Routes outbound private/group messages, handles message deduplication, ACKs, retry queues, typing indicators, and presence updates.

#### Methods
- `send_private(recipient, recipient_pk, plaintext) -> awaitable<string>`: Encrypts and sends private message.
- `send_group(group_id, plaintext) -> awaitable<string>`: Fans out encrypted group message to all members.
- `broadcast_presence(status) -> awaitable<void>`: Sends presence update frame.
- `send_typing(to, is_typing) -> awaitable<void>`: Sends typing indicator frame.

---

## 16. Group Manager

- **Header**: [`include/chat/group_manager.hpp`](file:///d:/p2p_chat/include/chat/group_manager.hpp)
- **Source**: [`src/chat/group_manager.cpp`](file:///d:/p2p_chat/src/chat/group_manager.cpp)

### `p2p::chat::GroupManager`
Manages group membership, symmetric key generation, and key rotation.

#### Methods
- `create_group(name, members) -> awaitable<GroupInfo>`: Creates new group and generates AES-256 group key.
- `add_member(group_id, member, pk)`: Adds member and sends encrypted group key.
- `remove_member(group_id, member)`: Removes member and triggers group key rotation.

---

## 17. File Transfer Manager

- **Header**: [`include/chat/file_transfer.hpp`](file:///d:/p2p_chat/include/chat/file_transfer.hpp)
- **Source**: [`src/chat/file_transfer.cpp`](file:///d:/p2p_chat/src/chat/file_transfer.cpp)

### `p2p::chat::FileTransferManager`
Handles chunked, encrypted, resumable file transfers.

#### Methods
- `send_file(recipient, recipient_pk, file_path) -> awaitable<string>`: Initiates outbound transfer.
- `handle_chunk(...)`: Writes inbound 64 KB chunk to disk.
- `cancel(transfer_id)` / `pause(transfer_id)` / `resume(transfer_id)`: Transfer controls.

---

## 18. P2P Node Orchestrator

- **Header**: [`include/chat/p2p_node.hpp`](file:///d:/p2p_chat/include/chat/p2p_node.hpp)
- **Source**: [`src/chat/p2p_node.cpp`](file:///d:/p2p_chat/src/chat/p2p_node.cpp)

### `p2p::P2PNode`
Top-level façade class unifying all subsystems into a simple high-level API.

#### Methods
- `init()`: Loads or creates identity, opens SQLite database, instantiates sub-components.
- `start()`: Binds network sockets, connects to bootstrap nodes, and launches background timers.
- `stop()`: Shuts down all sub-components cleanly.
- `send_message(recipient_hex_id, text) -> string`: Public API to send private chat message.
- `create_group(name, members_hex) -> string`: Public API to create group chat.
- `send_file(recipient_hex_id, file_path) -> string`: Public API to send file.

---

## 19. Interactive CLI

- **Source**: [`src/main.cpp`](file:///d:/p2p_chat/src/main.cpp)

Command-line user interface providing interactive commands:
- `msg <recipient_id> <text>`: Send private chat message.
- `mkgroup <name> <peer1> <peer2>`: Create group chat.
- `gmsg <group_id> <text>`: Send group message.
- `sendfile <recipient_id> <path>`: Send file.
- `info`: Display local Node ID and alias.
- `help`: Display command list.
