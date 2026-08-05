# Complete High-Level Design (HLD) Document
## Distributed Peer-to-Peer Chat Application (Modern C++23)

---

## 1. Definition / Introduction / System Story (Domain Analysis)

### 1.1 System Definition & Purpose
The **Distributed Peer-to-Peer Chat Application** is a serverless, fully decentralized, end-to-end encrypted (E2EE) instant messaging and file transfer platform built in **Modern C++23**. 

The system enables users (peers) to discover each other dynamically across global networks, establish direct encrypted communications, exchange real-time private and group messages, transfer large files in parallel chunks, and synchronize message history **without relying on any central messaging servers, central databases, or persistent cloud infrastructure**.

### 1.2 Problem Statement
Traditional instant messaging platforms (e.g., WhatsApp, Signal, Telegram) rely on centralized cloud server infrastructure for user discovery, message relay, push notifications, and media storage. This central model introduces critical vulnerabilities:
1. **Single Points of Failure & Outages**: Central server downtime renders the entire network unusable.
2. **Privacy Risks & Surveillance**: Centralized servers maintain metadata logs (IP addresses, contact graphs, message timestamps) susceptible to data breaches, government subpoenas, or insider misuse.
3. **Censorship & Regional Blocking**: Authorities can easily block central server IP ranges or domain names to silence communications.
4. **Bandwidth Costs & Infrastructure Overhead**: Relaying terabytes of media transfers through centralized server farms incurs immense operational costs.

### 1.3 System Narrative / Real-World Story
To understand every architectural decision made in this project, consider the real-world operational narrative of Alice and Bob:

```
[ Alice (Coffee Shop Wi-Fi) ]                               [ Bob (Home Fiber Wi-Fi) ]
 (Behind Symmetric NAT)                                      (Behind Port-Restricted NAT)
         │                                                               │
         ├────────────────── 1. Query STUN Server ──────────────────────┤
         │                   (Discover Public IP:Port)                   │
         ▼                                                               ▼
 ┌────────────────┐                                            ┌────────────────┐
 │ STUN Response  │                                            │ STUN Response  │
 │ (203.0.113.4)  │                                            │ (198.51.100.8) │
 └───────┬────────┘                                            └───────┬────────┘
         │                                                               │
         ├────────────── 2. Bootstrap Join via Node C ───────────────────┤
         │               (Iterative Kademlia Lookup)                     │
         ▼                                                               ▼
 ┌──────────────────────────────────────────────────────────────────────────────┐
 │                    Kademlia Distributed Hash Table (DHT)                      │
 │   - Alice NodeID: 0x4F2A...                    - Bob NodeID: 0x9B1C...       │
 │   - Stores encrypted contact info              - Stores encrypted contact info│
 └──────────────────────────────────────┬───────────────────────────────────────┘
                                        │
                         3. Direct P2P Path Discovery
                         (UDP Hole Punching / TCP Dial)
                                        │
                                        ▼
 ┌──────────────────────────────────────────────────────────────────────────────┐
 │                     Authenticated E2EE P2P TCP Channel                        │
 │  - Ephemeral X25519 ECDH Handshake + HKDF-SHA256 Session Derivation           │
 │  - AES-256-GCM Payload Encryption with Monotonic 64-bit Nonce Counter         │
 │  - Zlib Deflate Compression + Length-Prefixed Binary Framing                  │
 └──────────────────────────────────────────────────────────────────────────────┘
```

1. **Initialization & Identity**: Alice launches the app. It generates or loads her persistent `Ed25519` cryptographic identity seed. Her 160-bit `NodeId` is calculated as `BLAKE2b-160(Ed25519_PubKey)`.
2. **External Endpoint Discovery**: Alice's node sends an async STUN request (`RFC 5389`) to a STUN server to discover her public IP address and port mapping (*Server-Reflexive Candidate*).
3. **Network Bootstrapping**: Alice connects to a known bootstrap node solely to introduce herself to the network graph. Her node issues iterative Kademlia `FIND_NODE` queries for her own `NodeId`, quickly populating her local 160 K-buckets with nearby active peers.
4. **Decentralized Contact Resolution**: Alice wishes to message Bob (`NodeId: 0x9B1C...`). Her node executes an iterative DHT lookup `find_node(Bob_NodeId)` across the P2P network to obtain Bob's current IP address, port, and public key.
5. **NAT Traversal & Hole Punching**: If direct TCP dialing is blocked by NAT firewalls, Alice and Bob initiate an Interactive Connectivity Establishment (ICE) check list. They exchange candidates and transmit simultaneous UDP hole-punching packets to punch holes in their respective NAT firewalls.
6. **Encrypted Handshake**: Alice dials Bob's endpoint. They perform an ephemeral `X25519` Diffie-Hellman key exchange authenticated by their `Ed25519` identity signatures, deriving bi-directional AES-256-GCM session keys via `HKDF-SHA256`.
7. **Messaging & Media Transfer**: Alice sends a private text message and a 50 MB video file. The text is encrypted and framed into an 8-byte length-prefixed packet. The video file is split into 64 KB chunks, each encrypted with a dedicated per-file AES-256 key, sent in parallel, and verified upon receipt using SHA-256 chunk/file digests.
8. **Offline Messaging & Resiliency**: If Bob goes offline, Alice's node encapsulates the encrypted message into an `OfflineMessageStore` DHT payload and stores it across the $K$ closest DHT nodes to Bob's ID. When Bob reconnects, his node queries the DHT for stored messages and retrieves them.

---

## 2. System Actors

| Actor | Type | Description / Responsibilities |
|---|---|---|
| **Local Peer (User)** | Primary Human / Node | Generates identity, initiates private/group chats, sends files, and configures local app settings. |
| **Remote Peer** | Secondary Node | Receives messages/files, responds to Kademlia RPCs, participates in group chats. |
| **Bootstrap Node** | Infrastructure Node | A fixed entry-point peer used *only* during initial application startup to assist joining nodes in discovering initial K-bucket neighbors. Participates fully as a standard DHT peer. |
| **STUN Server** | External Service | Public STUN server (`RFC 5389`) queried via UDP to discover server-reflexive public IP:Port mappings. |
| **Group Admin Peer** | Specialized Peer | A peer who creates a group, manages member access lists, issues symmetric group keys, and triggers key rotation on member removal. |

---

## 3. Requirements Discovery (Q&A)

### 3.1 Product Questions ("What should the system do?")
- **Q**: Can users communicate if all central servers are down?
  - **A**: Yes. The application uses a Kademlia DHT for peer discovery and direct P2P TCP/UDP sockets for messaging. No central server is needed after bootstrap.
- **Q**: How are users identified without usernames or phone numbers?
  - **A**: Users are identified by cryptographic `Ed25519` public identity keys and their corresponding 160-bit `NodeId` hashes.
- **Q**: Does the system support group chats and file transfers?
  - **A**: Yes. Group chats use distributed symmetric key management. File transfers use chunked 64 KB streaming with parallel transfers and SHA-256 hash verification.

### 3.2 Scale Questions ("How big is the system?")
- **Q**: What is the target network scale?
  - **A**: The system is designed to support up to **1,000,000 active concurrent peers** globally.
- **Q**: What is the expected message volume per peer?
  - **A**: An average peer sends/receives **100 messages/day** and **5 file transfers/day**, with peak message rates of **50 msgs/sec** during active group chats.

### 3.3 Performance Questions ("How should the system behave?")
- **Q**: What is the target latency for direct peer messages?
  - **A**: Sub-**50ms** end-to-end delivery latency for established P2P connections; sub-**500ms** for DHT-based node discovery.
- **Q**: What is the maximum supported file transfer size?
  - **A**: Files up to **4 GB** in size, split into 64 KB chunks with parallel multi-chunk streaming.

### 3.4 Business & Operational Questions
- **Q**: What are the zero-cost bandwidth requirements?
  - **A**: All chat and file transfer bandwidth is borne by the participating peers. Zero central bandwidth overhead.
- **Q**: How are offline messages handled without central servers?
  - **A**: Offline messages are encrypted, signed, and stored on the $K=20$ closest DHT storage nodes surrounding the offline recipient's `NodeId` for up to 24 hours.

---

## 4. System Requirements

### 4.1 Functional Requirements (FR)
- **FR-1 (Identity Management)**: Generates and persists Ed25519 identity keypairs and calculates 160-bit NodeIDs.
- **FR-2 (Peer Discovery)**: Discovers peers dynamically using a Kademlia DHT (`FIND_NODE`, `FIND_VALUE`, `STORE`).
- **FR-3 (NAT Traversal)**: Discovers public IP:Port via STUN (RFC 5389) and performs UDP hole punching.
- **FR-4 (End-to-End Encryption)**: Performs X25519 ECDH key exchange, HKDF key derivation, and AES-256-GCM message encryption.
- **FR-5 (Private Messaging)**: Delivers 1-on-1 text messages with delivery ACKs, read receipts, and typing indicators.
- **FR-6 (Group Chat)**: Manages group creation, membership updates, group key distribution, and key rotation.
- **FR-7 (File Transfer)**: Transfers files in 64 KB encrypted chunks with resume support and SHA-256 verification.
- **FR-8 (Offline Messaging)**: Temporarily stores encrypted messages on nearest DHT nodes when recipient is offline.
- **FR-9 (Local Storage)**: Stores identity, peer cache, chat history, and config in local SQLite3 (WAL mode).

### 4.2 Non-Functional Requirements (NFR)
- **NFR-1 (Latency)**: Direct P2P delivery latency $< 50$ms. DHT lookup convergence $< 500$ms.
- **NFR-2 (Scalability)**: Routing table scaling $O(\log N)$ hops for $N = 1,000,000$ peers.
- **NFR-3 (Availability & Fault Tolerance)**: Self-healing Kademlia routing table; multi-node value replication ($K=20$).
- **NFR-4 (Security & Confidentiality)**: Authenticated encryption (AES-256-GCM), forward secrecy, and 64-bit monotonic nonce replay defense.
- **NFR-5 (Zero Memory Leaks & Reliability)**: RAII resource management, zero memory leaks, and exception safety in C++23.

### 4.3 Business Rules
- **BR-1**: Group keys must be rotated immediately whenever a member is removed from a group.
- **BR-2**: Files must be hashed before and after transfer; if SHA-256 verification fails, the file must be deleted.
- **BR-3**: Offline messages in DHT storage must expire after 24 hours.

---

## 5. Constraints & Assumptions

### 5.1 Constraints
- **Constraint 1 (No Central Infrastructure)**: No reliance on external servers except public STUN servers and initial bootstrap IP.
- **Constraint 2 (Memory Boundary)**: Maximum RAM footprint per peer process must remain below **100 MB** under full load.
- **Constraint 3 (Cross-Platform)**: C++23 source code must compile cleanly on Linux, Windows 10/11, and macOS.

### 5.2 Assumptions
- **Assumption 1**: At least one bootstrap node IP:Port is reachable during initial network join.
- **Assumption 2**: At least 70% of network peers operate behind Cone or Port-Restricted NATs amendable to UDP hole punching.
- **Assumption 3**: System clocks across peers are synchronized within a 5-minute skew window via NTP.

---

## 6. Back-of-the-Envelope Capacity Planning

### 6.1 Traffic & Bandwidth Estimation
- **Network Peer Count ($N$)**: $1,000,000$ active nodes.
- **DHT Routing Table Overhead**: Each peer maintains $160 \times 20 = 3,200$ node entries ($\approx 200$ KB RAM).
- **Message Payload Size**: Average Chat Envelope = $500$ Bytes.
- **File Chunk Size**: Fixed at $64$ KB ($65,536$ Bytes).
- **Peak Throughput per Peer (File Transfer)**: 4 parallel chunks $\times 64$ KB = $256$ KB/s sustained bandwidth.

### 6.2 Storage Estimation (Local SQLite Database)
- **Chat Record Size**: $\approx 1$ KB per stored message (Base64 ciphertext + nonces + metadata).
- **Storage per 10,000 Messages**: $10,000 \times 1\text{ KB} = 10\text{ MB}$.
- **Storage Overhead**: Negligible on modern local SSD/HDDs. SQLite WAL mode requires $< 2$ MB buffer.

---

## 7. Core Data Entities & Initial Database Schema

```
┌──────────────────┐           ┌──────────────────┐           ┌──────────────────┐
│     Identity     │           │      Peers       │           │     Messages     │
├──────────────────┤           ├──────────────────┤           ├──────────────────┤
│ id (PK)          │           │ node_id (PK)     │           │ message_id (PK)  │
│ alias            │           │ host             │           │ conversation_id  │
│ ed25519_seed_b64 │           │ port             │           │ is_outgoing      │
│ ed25519_pub_b64  │           │ last_seen_ms     │           │ ciphertext_b64   │
└──────────────────┘           │ fail_count       │           │ nonce_b64        │
                               └──────────────────┘           │ sent_at_ms       │
                                                              │ delivery_status  │
                                                              └──────────────────┘
                                                                        │
┌──────────────────┐           ┌──────────────────┐                     │
│  group_members   │           │      Groups      │                     │
├──────────────────┤           ├──────────────────┤                     │
│ group_id (PK,FK) │◄──────────│ group_id (PK)    │◄────────────────────┘
│ node_id  (PK)    │           │ name             │
└──────────────────┘           │ group_key_b64    │
                               │ is_admin         │
                               └──────────────────┘
```

---

## 8. API & Interface Design

### 8.1 Application Core API (`P2PNode`)

```cpp
namespace p2p {

class P2PNode {
public:
    explicit P2PNode(const Config& cfg);
    void init();   // Loads identity, opens DB, constructs components
    void start();  // Binds sockets, gathers STUN, connects to bootstrap, joins DHT
    void stop();   // Gracefully shuts down network loops

    // Core Messaging API
    std::string send_message(const std::string& recipient_hex_id, const std::string& text);
    std::string create_group(const std::string& name, const std::vector<std::string>& member_hex_ids);
    std::string send_group_message(const std::string& group_id, const std::string& text);
    std::string send_file(const std::string& recipient_hex_id, const std::string& file_path);

    // Callbacks
    void on_message_received(chat::OnPrivateMessage cb);
    void on_group_message_received(chat::OnGroupMessage cb);
    void on_file_progress(chat::ProgressCallback cb);
};

} // namespace p2p
```

---

## 9. High-Level Architecture Design (Naive vs. Evolved Architecture)

### 9.1 Naive Solution (Basic Approach)
- **Discovery**: Single central HTTP server storing user IP addresses.
- **Networking**: Blocking synchronous TCP sockets per connection (1 thread per peer).
- **Security**: Plaintext JSON packets over TCP.
- **Limitations**: Fails NFR-1 (Latency), NFR-2 (Scalability), and NFR-4 (Security). Single central server bottleneck.

### 9.2 Evolved Naive Container Diagram (C4 Model - Level 2)

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                          P2P Chat App (Container)                           │
│                                                                             │
│  ┌────────────────────┐      ┌────────────────────┐  ┌───────────────────┐  │
│  │   CLI Interface    │─────►│  P2PNode Façade    │─►│ Database (SQLite) │  │
│  └────────────────────┘      └─────────┬──────────┘  └───────────────────┘  │
│                                        │                                    │
│             ┌──────────────────────────┼──────────────────────────┐         │
│             ▼                          ▼                          ▼         │
│  ┌────────────────────┐     ┌────────────────────┐     ┌──────────────────┐ │
│  │ ConnectionManager  │     │  DhtNode (Kademlia)│     │ CryptoManager    │ │
│  └─────────┬──────────┘     └─────────┬──────────┘     └──────────────────┘ │
│            │                          │                                     │
└────────────┼──────────────────────────┼─────────────────────────────────────┘
             │ TCP Streams              │ UDP STUN & DHT RPCs
             ▼                          ▼
      [ Remote Peers ]           [ STUN / DHT Network ]
```

---

## 10. Detailed Design, Bottleneck Analysis & Optimal Solutions

### 10.1 Bottleneck 1: High Thread Overhead & Blocking I/O
- **Problem**: Creating a thread per TCP connection scales poorly beyond 500 connections ($O(M)$ thread context switching).
- **Optimal Solution (Satisfying NFR-1 & NFR-2)**: Implement `IoContextPool` servicing non-blocking socket I/O via Boost.Asio and C++20/23 coroutines (`boost::asio::awaitable`). A small pool of 2–4 worker threads handles thousands of concurrent socket events with zero blocking calls.

### 10.2 Bottleneck 2: NAT Firewall Rejection
- **Problem**: 80% of residential peers cannot receive inbound TCP connections due to router NAT firewalls.
- **Optimal Solution (Satisfying NFR-3)**: Implement STUN client discovery (RFC 5389) and Interactive Connectivity Establishment (ICE / RFC 5245) with simultaneous UDP Hole Punching to open temporary firewall filters.

### 10.3 Bottleneck 3: Man-in-the-Middle & Replay Attacks
- **Problem**: Network observers could intercept or replay chat packets.
- **Optimal Solution (Satisfying NFR-4)**: Combine `Ed25519` identity signatures, `X25519` ECDH key exchange, `HKDF-SHA256` key derivation, and `AES-256-GCM` encryption with a 64-bit monotonic sequence counter inside a 12-byte nonce.

---

## 11. Final High-Level Architecture Diagram

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                   Final Evolved P2P Architecture                           │
│                                                                             │
│                     ┌──────────────────────────┐                            │
│                     │   CLI / User Application │                            │
│                     └─────────────┬────────────┘                            │
│                                   │                                         │
│                     ┌─────────────▼────────────┐                            │
│                     │      P2PNode Façade      │                            │
│                     └─────────────┬────────────┘                            │
│                                   │                                         │
│       ┌───────────────────────────┼───────────────────────────┐             │
│       ▼                           ▼                           ▼             │
│ ┌───────────┐               ┌───────────┐               ┌───────────┐       │
│ │  Message  │               │   Group   │               │   File    │       │
│ │  Router   │               │  Manager  │               │  Manager  │       │
│ └─────┬─────┘               └─────┬─────┘               └─────┬─────┘       │
│       │                           │                           │             │
│       └───────────────────────────┼───────────────────────────┘             │
│                                   ▼                                         │
│ ┌───────────────┐           ┌───────────┐               ┌───────────┐       │
│ │ CryptoManager │◄─────────►│  DhtNode  │◄─────────────►│ Database  │       │
│ │ (Ed25519/AES) │           │ (Kademlia)│               │  (SQLite) │       │
│ └───────────────┘           └─────┬─────┘               └───────────┘       │
│                                   │                                         │
│                                   ▼                                         │
│ ┌───────────────┐           ┌───────────┐               ┌───────────┐       │
│ │ ConnectionMgr │◄─────────►│  NatTrav  │◄─────────────►│ IoContext │       │
│ │  (TCP Server) │           │(ICE/STUN) │               │   Pool    │       │
│ └───────┬───────┘           └─────┬─────┘               └───────────┘       │
└─────────┼─────────────────────────┼─────────────────────────────────────────┘
          │ TCP Framing             │ UDP STUN/Hole Punch
          ▼                         ▼
   [ Remote Peer ]           [ DHT Network ]
```

---

## 12. Non-Functional Requirements (NFR) Validation

| NFR Attribute | Design Choice / Solution | How NFR is Satisfied |
|---|---|---|
| **NFR-1 (Latency)** | Non-blocking Asio coroutines + direct P2P sockets | Direct TCP socket streams bypass central relays, achieving sub-50ms latency. |
| **NFR-2 (Scalability)** | Kademlia 160-bit XOR metric DHT | Iterative lookup converges in $O(\log N)$ steps, scaling easily to 1,000,000 nodes. |
| **NFR-3 (Availability)** | $K=20$ multi-node DHT value replication | Stored values and offline messages are replicated across 20 nearest nodes. |
| **NFR-4 (Security)** | Ed25519 + X25519 + AES-256-GCM + Monotonic Nonces | Guarantees E2EE, forward secrecy, authenticity, and total immunity to replay attacks. |
| **NFR-5 (Reliability)** | SQLite WAL mode + RAII smart pointers | Prevents DB corruption on power loss and guarantees zero memory leaks in C++23. |

---

## 13. End-to-End Data Flow Diagram (DFD)

```
[ User Input: "Hello" ]
          │
          ▼
(1.0 P2PNode: send_message)
          │
          ▼
(2.0 MessageRouter: build_envelope) ──► Encrypt Plaintext ──► [CryptoManager]
          │
          ▼
(3.0 Database: insert_message) ──► Write Local Record ──► [SQLite WAL DB]
          │
          ▼
(4.0 ConnectionManager: send_to) ──► Format 8-Byte Frame ──► [Frame Header: Len + Flags]
          │
          ▼
(5.0 TCP Socket Stream) ──► Encrypted Transmission ──► [Remote Peer Socket]
          │
          ▼
[ Remote Peer ] ──► Decrypt & Verify Nonce ──► Display Chat & Emit ACK Frame
```
