# Student & Engineering Guide: How to Think & Build a Distributed P2P System

## 1. Introduction & Mindset Shift

Building a production-grade decentralized peer-to-peer (P2P) system requires a fundamental mindset shift from standard client-server architecture.

### Client-Server vs. Peer-to-Peer Thinking

```
Client-Server Model:                        Peer-to-Peer (P2P) Model:
┌──────────┐                                ┌──────────┐        ┌──────────┐
│  Client  ├──┐                             │  Peer A  │◄──────►│  Peer B  │
└──────────┘  │  ┌──────────────┐           └────┬─────┘        └────┬─────┘
              ├─►│ Central Server│                ▲                  ▲
┌──────────┐  │  └──────────────┘                │                  │
│  Client  ├──┘                             ┌────┴─────┐            │
└──────────┘                                │  Peer C  │◄───────────┘
                                            └──────────┘
```

- **Client-Server**: The central server handles authentication, message routing, database storage, and push notifications. If the server is up, everything works. If it goes down, the application stops.
- **P2P Model**: Every node is simultaneously a **client** (requesting data) and a **server** (routing messages, serving DHT lookups, storing offline messages). There is no central authority to rely on.

---

## 2. Step-by-Step Problem Decomposition

When faced with a complex system like this, **never try to write code immediately**. Break down the problem into 6 logical layers from bottom to top:

```
┌────────────────────────────────────────────────────────┐
│ Phase 6: Application Features (Chat, Groups, Files)    │
├────────────────────────────────────────────────────────┤
│ Phase 5: Cryptography & Security (E2EE, Nonces)       │
├────────────────────────────────────────────────────────┤
│ Phase 4: Peer Discovery (Kademlia DHT)                 │
├────────────────────────────────────────────────────────┤
│ Phase 3: NAT Traversal (STUN, UDP Hole Punching)       │
├────────────────────────────────────────────────────────┤
│ Phase 2: Transport & Framing (TCP, Serialization)      │
├────────────────────────────────────────────────────────┤
│ Phase 1: Core Network I/O & Thread Pool (Boost.Asio)   │
└────────────────────────────────────────────────────────┘
```

---

## 3. The 6-Phase Engineering Mental Model

### Phase 1: How do I handle asynchronous I/O efficiently?
- **Question**: How do I handle hundreds of network connections without spawning hundreds of threads?
- **Student Thought Process**: I need an event loop model. `Boost.Asio` provides `io_context`. By running a small thread pool (e.g. 2–4 threads) servicing an `io_context` pool, I can handle async I/O efficiently using C++20 coroutines (`boost::asio::awaitable`).

### Phase 2: How do bytes move across the wire safely?
- **Question**: How do I know where one message ends and another begins over a TCP stream?
- **Student Thought Process**: TCP is a stream of bytes, not packets. I need **Length-Prefixed Framing**. Prefix every packet with an 8-byte header: `[4 bytes length | 1 byte flags | 1 byte version | 2 bytes reserved]`. After the header, I send a Google Protobuf binary blob (`p2p.Envelope`).

### Phase 3: How do peers find each other behind residential routers?
- **Question**: How can Peer A talk to Peer B if both are behind home Wi-Fi routers (NATs)?
- **Student Thought Process**:
  1. Peer A queries a public **STUN server** (`stun.l.google.com`) to find its public IP:Port (*Server-Reflexive Address*).
  2. Peer A and Peer B exchange their public IP:Ports via the network.
  3. Both peers send simultaneous **UDP Hole Punching** packets to open stateful firewall filters on their respective routers.

### Phase 4: How do peers discover each other without a central server?
- **Question**: If there is no central server database of online users, how do I find Peer X's IP address?
- **Student Thought Process**: Use a **Distributed Hash Table (DHT)** like **Kademlia**:
  - Assign every peer a 160-bit `NodeId` based on `BLAKE2b(PublicKey)`.
  - Calculate distance between nodes using bitwise XOR ($\text{Distance} = A \oplus B$).
  - Maintain 160 `KBuckets` holding nearest known nodes.
  - Implement iterative lookup (`FIND_NODE` / `FIND_VALUE`) to search the network graph logarithmically ($O(\log N)$ hops).

### Phase 5: How do I ensure privacy and identity?
- **Question**: How do I prevent ISPs or malicious nodes from reading or tampering with messages?
- **Student Thought Process**:
  - **Identity**: Generate a persistent `Ed25519` keypair. The public key forms the identity. Sign every handshake.
  - **Session Confidentiality**: For every connection, generate ephemeral `X25519` Diffie-Hellman keys and derive session keys via `HKDF-SHA256`.
  - **Symmetric Encryption**: Encrypt message payloads using `AES-256-GCM`.
  - **Replay Defense**: Embed a 64-bit monotonic sequence counter in a 12-byte nonce.

### Phase 6: How do I implement actual chat features?
- **Question**: How do private messages, group chats, file transfers, and history work?
- **Student Thought Process**:
  - **Private Chat**: Dial recipient TCP socket. Send encrypted `ChatMessage`. If offline, store in local SQLite and retry with exponential backoff.
  - **Group Chat**: Creator generates a symmetric `Group Key` (AES-256) and distributes it encrypted to members. Group messages are encrypted with the group key and fanned out to all member NodeIDs.
  - **File Transfer**: Break files into 64 KB chunks. Encrypt each chunk with a per-file key. Compute SHA-256 hashes per chunk and for the full file to verify integrity upon receipt.
  - **Persistence**: Store history, peer cache, identity, and group states in SQLite3 running in WAL mode for crash safety.

---

## 4. How to Approach Building This Project as a Student

If you are building this project from scratch:

1. **Week 1 — Foundation**: Set up CMake, Boost.Asio, spdlog, and Protobuf. Write a simple coroutine TCP echo client and server with 8-byte length prefixing.
2. **Week 2 — Cryptography**: Integrate `libsodium` & `OpenSSL`. Implement `Ed25519` identity signing, `X25519` ECDH, and `AES-256-GCM` encryption helper functions.
3. **Week 3 — Kademlia DHT**: Implement `NodeId` XOR distance, `KBucket`, `RoutingTable`, and `DhtNode` with iterative lookup coroutines. Test with 5 local peer processes.
4. **Week 4 — STUN & NAT**: Write an async STUN client to discover external mapped addresses. Implement basic UDP hole punching.
5. **Week 5 — Messaging & Storage**: Create the SQLite schema (`Database`) and write the `MessageRouter` with retry queue and deduplication.
6. **Week 6 — Group Chat, File Transfer & CLI**: Build `GroupManager`, `FileTransferManager` chunking, and the interactive `main.cpp` CLI.
