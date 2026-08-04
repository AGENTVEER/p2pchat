# Distributed Peer-to-Peer Chat Application Architecture

## 1. System Overview
This project is a production-grade, serverless, decentralized peer-to-peer (P2P) messaging application implemented in **Modern C++23**. 
After an initial bootstrap node interaction (to join the routing table), all communication occurs directly between nodes via direct TCP socket connections or DHT relays.

---

## 2. Component Architecture Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                     Application Layer                       │
│       CLI / Private Chat / Group Chat / File Transfer       │
├──────────────────────────┬──────────────────────────────────┤
│      Message Router      │        Group / File Manager      │
├──────────────────────────┴──────────────────────────────────┤
│                     Messaging Layer                         │
│         Reliable Delivery / Ordering / Dedup / Retry        │
├──────────────────────────┬──────────────────────────────────┤
│     Crypto Layer         │       Storage Layer              │
│  Ed25519 / X25519 / AES  │   SQLite3 WAL / Peer Cache       │
├──────────────────────────┴──────────────────────────────────┤
│                     Transport Layer                         │
│       TCP framing / Heartbeat / Reconnect / Coroutines      │
├──────────────────────────┬──────────────────────────────────┤
│     NAT Traversal        │       DHT (Kademlia)             │
│  ICE / STUN / Hole Punch │   160-bit XOR / K-Buckets / RPCs  │
├──────────────────────────┴──────────────────────────────────┤
│                  Network I/O (Boost.Asio)                   │
│          IoContextPool / Strand / Async Sockets             │
└─────────────────────────────────────────────────────────────┘
```

---

## 3. Key Components & Implementation Details

### 3.1 Network I/O (`p2p::network::IoContextPool`)
- Manages a pool of worker threads running separate `boost::asio::io_context` instances.
- Uses round-robin context allocation and `boost::asio::strand` to prevent race conditions on handlers.

### 3.2 Transport Layer (`p2p::transport::Connection` & `ConnectionManager`)
- **Binary Framing**: Length-prefixed 8-byte header `[4-byte Length | 1-byte Flags | 1-byte Version | 2-byte Reserved]`.
- **Compression**: Automatic zlib deflate/inflate compression for payloads > 512 bytes.
- **Heartbeat & Reconnect**: Keepalive interval (30s) and timeout detection (120s) with exponential backoff.
- **Handshake**: Ephemeral X25519 key exchange per connection for session key derivation.

### 3.3 Peer Discovery (`p2p::dht::DhtNode` & `RoutingTable`)
- Full **Kademlia DHT** implementation using 160-bit NodeIDs and XOR distance metric.
- 160 K-buckets with size $K=20$ and concurrency parameter $\alpha=3$.
- RPCs implemented: `PING`, `PONG`, `FIND_NODE`, `FIND_VALUE`, `STORE`.
- Iterative lookup algorithm with convergence check and periodic bucket refresh.

### 3.4 Security & Cryptography (`p2p::crypto::CryptoManager`)
- **Identity Keys**: Ed25519 digital signatures (via libsodium `crypto_sign`).
- **Session Keys**: Ephemeral X25519 Diffie-Hellman + HKDF-SHA256 key derivation.
- **Symmetric Encryption**: AES-256-GCM authenticated encryption with monotonic 64-bit nonce counters to block replay attacks.
- **NodeID Generation**: 160-bit BLAKE2b hash of the public Ed25519 identity key.

### 3.5 NAT Traversal (`p2p::nat::NatTraversal` & `StunClient`)
- **STUN Client**: RFC 5389 compliant Binding Requests to discover Server-Reflexive candidates (`XOR-MAPPED-ADDRESS`).
- **ICE Candidate Gathering**: Host, Server-Reflexive, and Relay candidate prioritized according to RFC 5245.
- **Hole Punching**: Simultaneous UDP hole punching to establish direct peer connectivity across NATs.

### 3.6 Storage (`p2p::storage::Database`)
- Persistent SQLite3 database operating in **Write-Ahead Logging (WAL)** mode.
- Stores identity keys, known routing peers, encrypted chat history, group memberships, and file transfer states.

---

## 4. Building the Application

### Prerequisites
- C++23 compliant compiler (GCC 13+, Clang 16+, MSVC 2022)
- CMake 3.26+
- OpenSSL 3.0+
- Protobuf
- Boost 1.84+
- libsodium

### Build Commands

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --parallel
```

### Running

1. **Start Bootstrap Node**:
   ```bash
   ./bootstrap/p2p_bootstrap 9000
   ```

2. **Start Peer Node**:
   ```bash
   ./src/p2p_chat_app
   ```
