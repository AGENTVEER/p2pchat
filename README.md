# P2P Chat — C++23 Production-Quality P2P Application

A fully decentralised, end-to-end encrypted peer-to-peer chat application built in **C++23** with Boost.Asio, libsodium, SQLite3, Protocol Buffers, and Kademlia DHT.

---

## Features

| Feature | Status |
|---|---|
| End-to-end encrypted messaging (XChaCha20-Poly1305) | ✅ |
| Mutual authentication (Ed25519) | ✅ |
| Forward-secret key exchange (X25519 + HKDF-Blake2b) | ✅ |
| ICE/NAT traversal (STUN + TURN + relay fallback) | ✅ |
| Group chat with key rotation | ✅ |
| File transfer with resumption (chunked, bitfield tracking) | ✅ |
| Kademlia DHT peer discovery | ✅ |
| Offline message store | ✅ |
| SQLite WAL-mode persistence | ✅ |
| Replay attack prevention (sliding window) | ✅ |
| Multi-platform CI (Linux / Windows / macOS) | ✅ |

---

## Architecture

```
┌────────────────────────────────────────────────────────────────┐
│                         NodeAPI (Public Facade)                │
├──────────┬──────────┬──────────┬───────────┬───────────────────┤
│ Messaging│  Groups  │  Files   │    DHT    │  Identity/Peer    │
│  Service │  Service │  Service │  Service  │  Manager          │
├──────────┴──────────┴──────────┴───────────┴───────────────────┤
│            Delivery Manager / Router / Tracker                 │
├─────────────────────────────────────────────────────────────────┤
│ Connection Manager │ ConnectionPool │ ConnectionFactory        │
│        ICEAgent    │  STUN/TURN     │  Connectivity Checker    │
├─────────────────────────────────────────────────────────────────┤
│   TcpTransport │ UdpTransport │ QuicTransport (TCP-backed)    │
├─────────────────────────────────────────────────────────────────┤
│  SodiumHandshake │ SodiumCryptoProvider │ SecureSession        │
├─────────────────────────────────────────────────────────────────┤
│  SQLite Repositories │ DatabaseConnectionPool │ Migrations     │
└─────────────────────────────────────────────────────────────────┘
```

### Layer Dependency Rules

- `p2p_domain` — **no external dependencies**; pure domain model, state machines, ports
- `p2p_security` — libsodium only
- `p2p_persistence` — SQLite3 + nlohmann_json only
- `p2p_protocol` — protobuf only
- `p2p_network` — Boost.Asio + p2p_security + p2p_protocol
- `p2p_application` — orchestrates all layers
- `p2p_node` — composition root

---

## Building

### Prerequisites

- CMake ≥ 3.25
- C++23 capable compiler (GCC 13+, Clang 17+, MSVC 19.38+)
- vcpkg

### Quick Start

```bash
# Clone the repository
git clone https://github.com/your-org/p2p_chat.git
cd p2p_chat

# Bootstrap vcpkg (first time)
git clone https://github.com/microsoft/vcpkg.git
./vcpkg/bootstrap-vcpkg.sh   # or .bat on Windows

# Configure & build (Linux/macOS)
cmake --preset linux-release \
  -DCMAKE_TOOLCHAIN_FILE=vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build --preset linux-release --parallel

# Configure & build (Windows)
cmake --preset windows-release `
  -DCMAKE_TOOLCHAIN_FILE=vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build --preset windows-release --parallel
```

### Run Tests

```bash
ctest --preset linux-release --output-on-failure
```

---

## Usage

```bash
# Start a node on port 8888
./chat_node --port 8888 --db node1.db --storage ./files_node1

# Start a second node and connect to the first
./chat_node --port 9999 --db node2.db --bootstrap 127.0.0.1:8888

# Interactive REPL commands
/connect <peer-id-hex> <host:port>   # Connect to peer
/msg <peer-id-hex> <message>         # Send direct message
/group create MyGroup <peer-id-hex>  # Create group chat
/group msg <group-id-hex> <message>  # Send group message
/send <peer-id-hex> /path/to/file   # Transfer a file
/peers                               # List known peers
/id                                  # Print own peer ID
/quit                                # Exit
```

---

## Security Design

- **Key Exchange**: X25519 ephemeral Diffie-Hellman with forward secrecy per session
- **Authentication**: Ed25519 mutual authentication during handshake
- **Message Encryption**: XChaCha20-Poly1305 AEAD (libsodium `crypto_aead_xchacha20poly1305_ietf`)
- **Nonce Derivation**: 24-byte nonces derived from 64-bit monotonic send sequence counter
- **Replay Protection**: 64-bit sliding window per `ReceiveCryptoState`
- **Group Crypto**: `crypto_secretbox_easy` (XSalsa20-Poly1305) with per-group symmetric key
- **Key Rotation**: Group key rotated on every member add/remove event
- **Path Traversal**: `LocalFileStorage` rejects `..` path components

See [`docs/security/`](docs/security/) for detailed ADRs.

---

## Project Structure

```
p2p_chat/
├── apps/chat_node/main.cpp          # CLI entry point
├── cmake/                           # CMake modules
├── docs/                            # Architecture Decision Records + docs
├── include/p2p/                     # Public headers
│   ├── api/NodeAPI.hpp              # Public facade
│   ├── common/                      # Result<T>, Error, value objects
│   ├── domain/                      # Domain model + ports (no deps)
│   └── ports/                       # Repository/transport interfaces
├── migrations/                      # SQLite schema migrations
├── proto/                           # Protocol Buffer definitions
├── src/p2p/
│   ├── application/                 # Application services
│   ├── composition/                 # NodeBuilder + NodeRuntime
│   ├── infrastructure/
│   │   ├── crypto/                  # libsodium adapters
│   │   ├── filesystem/              # LocalFileStorage
│   │   ├── networking/              # Transports + ConnectionManager + ICE
│   │   ├── persistence/             # SQLite repositories
│   │   ├── protocol/handlers/       # Message handlers
│   │   └── serialization/           # BinaryFrameCodec + ProtoConverter
│   └── common/                      # Value object implementations
└── tests/
    ├── unit/                        # Unit tests
    ├── security/                    # Crypto tests
    ├── persistence/                 # SQLite integration tests
    └── protocol/                    # Frame codec tests
```

---

## License

MIT — see [LICENSE](LICENSE)
