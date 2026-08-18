# P2P Encrypted Chat Application (C++23)

A high-performance, modular, secure Peer-to-Peer Encrypted Chat Application implemented in modern standard **C++23** following Staff/Principal-level low-level design specifications.

---

## 🌟 Key Architectural Features

- **Decoupled Domain Layer**: Pure business logic (`Message`, `Group`, `FileTransfer`, `PeerRecord`) with zero infrastructure dependencies.
- **Asynchronous Boost.Asio Networking**: Fully non-blocking I/O with `io_context`, executors, strands, and thread-pooled frame dispatching.
- **Libsodium Cryptography**: Mutual X25519-Ed25519 authentication, ChaCha20-Poly1305 AEAD payload encryption, HKDF key derivation, replay protection window, and sequence-bound session rekeying.
- **Sliding-Window File Transfers**: Backpressure flow control with out-of-order chunk bitfields and reliable crash resumption.
- **Kademlia DHT Overlay**: Quota-enforced storage and cryptographically signed UDP datagrams for Eclipse attack mitigation.
- **SQLite3 Persistence**: Thread-safe connection pool with WAL mode (`PRAGMA journal_mode = WAL`), prepared statements, and per-peer delivery state tracking.

---

## 🛠️ Technology Stack

| Component | Technology |
|---|---|
| **Language** | C++23 |
| **Build System** | CMake >= 3.25 + Ninja |
| **Package Manager** | vcpkg (Manifest mode) |
| **Asynchronous I/O** | Boost.Asio |
| **Cryptography** | libsodium |
| **Persistence** | SQLite3 (WAL mode) |
| **Serialization** | Protocol Buffers (protobuf) |
| **Logging** | spdlog |
| **Testing** | GoogleTest (GTest) |

---

## 📂 Project Structure

```
p2p-chat/
├── vcpkg.json                  # Dependencies manifest
├── CMakeLists.txt              # Root build configuration
├── CMakePresets.json           # Presets for Release & Debug builds
├── proto/                      # Protocol Buffer definitions
├── include/p2p/
│   ├── common/                 # Result<T>, Error, Types, Hex, ChunkBitfield, SecureMemory
│   ├── domain/                 # Identity, Peer, Messaging, Delivery, Group, FileTransfer, DHT
│   ├── security/               # Libsodium Crypto, AEAD, Session, Rekeying, ReplayWindow
│   ├── persistence/            # DatabaseConnectionPool, SQLite Repositories (WAL)
│   ├── networking/             # Asio Transports, Handshake, Connection, ConnectionManager, ICE
│   ├── discovery/              # Kademlia DHT, RoutingTable, KBucket, StorageQuotaManager
│   ├── application/            # MessagingService, GroupService, FileService, TransferManager
│   ├── events/                 # Type-safe EventBus
│   └── runtime/                # NodeRuntime, NodeBuilder, NodeAPI, TaskExecutor
├── apps/p2p-node/              # Interactive CLI executable
└── tests/                      # Unit & integration test suites
```

---

## 🚀 Building & Running

### 1. Prerequisites
- C++23 compliant compiler (GCC 13+, Clang 16+, or MSVC 2022 v17.6+)
- CMake >= 3.25 & Ninja
- [vcpkg](https://vcpkg.io/) installed and `VCPKG_ROOT` environment variable configured.

### 2. Configure & Build
```bash
# Configure with vcpkg manifest mode
cmake --preset default

# Build all targets (libraries, executable, and tests)
cmake --build --preset default
```

### 3. Run Unit Tests
```bash
ctest --preset default
```

### 4. Launching P2P Chat Nodes
```bash
# Launch Node 1 on port 4000
./build/default/p2p_node 4000 node_4000.db

# Launch Node 2 on port 4001 in another terminal
./build/default/p2p_node 4001 node_4001.db
```
