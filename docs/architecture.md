# High-Level & System Architecture Documentation

## 1. System Overview

The **Distributed Peer-to-Peer Chat Application** is a decentralized, serverless, end-to-end encrypted messaging system built in **Modern C++23**. 
It eliminates reliance on centralized messaging servers, centralized user databases, or persistent relay infrastructure.

### Core Architectural Principles
- **Decentralization**: Nodes communicate directly over peer-to-peer TCP/UDP sockets after discovering each other via Kademlia DHT.
- **Bootstrapping Only for Discovery**: Bootstrap nodes are strictly utilized for joining the network graph. Once a peer has populated its routing table, it operates entirely independently of the bootstrap node.
- **End-to-End Encryption (E2EE)**: All chat payloads, group messages, and file transfers are encrypted at the application layer using modern cryptographic primitives (`Ed25519`, `X25519`, `AES-256-GCM`, `HKDF-SHA256`).
- **NAT Traversal**: Peer connections across residential routers and NAT gateways are established using Interactive Connectivity Establishment (ICE) techniques, including STUN binding and UDP hole punching.

---

## 2. High-Level System Architecture Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                     Application Layer                       │
│     Interactive CLI / P2PNode Orchestrator Façade           │
├──────────────────────────┬──────────────────────────────────┤
│      Message Router      │      Group & File Managers       │
│  Dedup, Retries, ACKs    │  Key Rotation, Chunked Transfer  │
├──────────────────────────┴──────────────────────────────────┤
│                     Messaging Layer                         │
│       Vector Clocks / Ordering / Delivery Status / Receipts │
├──────────────────────────┬──────────────────────────────────┤
│     Crypto Layer         │       Storage Layer              │
│  Ed25519 / X25519 / AES  │   SQLite3 WAL / Peer & Key Cache │
├──────────────────────────┴──────────────────────────────────┤
│                     Transport Layer                         │
│  Length-Prefixed Framing / Heartbeats / Zlib Compression    │
├──────────────────────────┬──────────────────────────────────┤
│     NAT Traversal        │       DHT (Kademlia)             │
│  ICE / STUN / Hole Punch │   160-bit XOR / K-Buckets / RPCs  │
├──────────────────────────┴──────────────────────────────────┤
│                  Network I/O (Boost.Asio)                   │
│         IoContextPool / Strands / Async Sockets             │
└─────────────────────────────────────────────────────────────┘
```

---

## 3. Component Hierarchy & Module Summary

| Component Module | Namespace | Directory Path | Core Class(es) | Description |
|---|---|---|---|---|
| **Common Utilities** | `p2p` | `include/common/` | `NodeId`, `Config`, `ThreadPool`, `Logger` | Basic data types, 160-bit XOR distance, JSON configuration parsing, spdlog logging, worker thread pool. |
| **Network I/O** | `p2p::network` | `include/network/` | `IoContextPool` | Multi-threaded Boost.Asio I/O loop management with strand execution bounds. |
| **Transport Layer** | `p2p::transport` | `include/transport/` | `Connection`, `ConnectionManager` | TCP framing, connection lifecycle, AES/zlib frame processing, keepalives, and connection pooling. |
| **Cryptography** | `p2p::crypto` | `include/crypto/` | `CryptoManager` | libsodium & OpenSSL wrapper: Ed25519 identity signatures, X25519 ECDH, HKDF key derivation, AES-256-GCM authenticated encryption, SHA-256/512. |
| **Kademlia DHT** | `p2p::dht` | `include/dht/` | `KBucket`, `RoutingTable`, `DhtNode` | 160-bit routing table with 160 K-buckets ($K=20$), iterative lookup, STORE/FIND_NODE/FIND_VALUE RPCs, value replication, and bucket refresh. |
| **NAT Traversal** | `p2p::nat` | `include/nat/` | `StunClient`, `NatTraversal` | RFC 5389 STUN candidate gathering, RFC 5245 ICE candidate pairing, priority calculation, and simultaneous UDP hole punching. |
| **Storage Layer** | `p2p::storage` | `include/storage/` | `Database` | SQLite3 database with Write-Ahead Logging (WAL) for persistent identity, peer routing cache, chat history, groups, and file state. |
| **Messaging & Chat** | `p2p::chat` | `include/chat/` | `MessageRouter` | Private chat dispatching, delivery status tracking, deduplication, retry queue with exponential backoff, presence, and typing indicators. |
| **Group Chat** | `p2p::chat` | `include/chat/` | `GroupManager` | Group management, membership fan-out, symmetric group key generation, and automated key rotation on member changes. |
| **File Transfer** | `p2p::chat` | `include/chat/` | `FileTransferManager` | 64 KB chunked file streaming, per-file AES-256-GCM keying, SHA-256 integrity verification, progress reporting, and pause/resume. |
| **P2P Node Orchestrator** | `p2p` | `include/chat/` | `P2PNode` | Central manager class unifying subsystem instantiation, identity loading/saving, and high-level messaging API. |

---

## 4. Threading & Concurrency Model

The application employs a highly efficient, non-blocking asynchronous concurrency architecture driven by **Boost.Asio** and **C++20/23 Coroutines (`boost::asio::awaitable`)**.

```
                           ┌──────────────────────────┐
                           │      Main Thread         │
                           │   CLI User Interface     │
                           └─────────────┬────────────┘
                                         │ async post
                                         ▼
                 ┌────────────────────────────────────────────────┐
                 │             IoContextPool (N Threads)          │
                 │                                                │
                 │  ┌──────────────────┐    ┌──────────────────┐  │
                 │  │  io_context #0   │    │  io_context #1   │  │
                 │  │  (Worker Thread) │    │  (Worker Thread) │  │
                 │  └────────┬─────────┘    └────────┬─────────┘  │
                 └───────────┼───────────────────────┼────────────┘
                             │                       │
                             ▼                       ▼
                     ┌───────────────┐       ┌───────────────┐
                     │ Connection #1 │       │ Connection #2 │
                     │   (Strand)    │       │   (Strand)    │
                     └───────────────┘       └───────────────┘
```

### Key Concurrency Protections
1. **Boost.Asio Strands**: Each `Connection` object owns an `asio::strand` to serialize read/write operations without locking heavy mutexes.
2. **Shared Mutexes (`std::shared_mutex`)**: Read-heavy structures such as the Kademlia `RoutingTable` and SQLite `Database` wrapper use read-write locks (`std::shared_lock` for read queries, `std::unique_lock` for table updates).
3. **Lock-Free Nonce Counters**: Session keys maintain 64-bit monotonic sequence counters (`uint64_t`) incremented inside strand-protected memory to prevent replay attacks.
4. **ThreadPool Offloading**: Heavy background computation (such as full-file SHA-256 hashing during file transfer initialization) is dispatched to an isolated `ThreadPool`.

---

## 5. Failure Scenarios & Fault Tolerance

| Scenario | Symptom / Failure Mode | Resolution & Mitigation Mechanism |
|---|---|---|
| **Node Crash / Sudden Disconnect** | TCP socket EOF or reset | `Connection` detects socket drop or heartbeat timeout (120s), triggers `on_disconnect`, and marks the peer as failed in `RoutingTable`. |
| **Direct Peer Unreachable** | Outbound TCP connection failure | `MessageRouter` automatically attempts DHT `FIND_NODE` lookup to resolve updated IP:Port. If still unreachable, queues message into `OutboundMessage` retry list with exponential backoff (2s, 4s, 8s, ...). |
| **STUN Server Outage** | STUN request timeout | `NatTraversal` falls back gracefully to Host candidates (local network IP), logging a warning without crashing. |
| **NAT Punching Failure** | Symmetric NAT or strict firewall | ICE check list exhausts candidate pairs. `NatTraversal` flags failure, prompting fallback to DHT value store relay (best-effort offline message store). |
| **Corrupted Packet / Replay Attack** | AES-256-GCM authentication tag failure or invalid sequence nonce | Decryption fails inside `CryptoManager`. Payload is immediately dropped, logged at error severity, and network frame discarded. |
| **Duplicate Message Delivery** | Network re-transmissions cause duplicate receipt | `MessageRouter` checks message UUID in atomic `seen_ids_` cache. Duplicate messages are silently acknowledged and discarded. |
| **Database Corruption / Power Cut** | Sudden process death during disk write | SQLite operate in **Write-Ahead Logging (WAL)** mode with `PRAGMA synchronous=NORMAL`, ensuring ACID compliance and zero corruption on crash. |
