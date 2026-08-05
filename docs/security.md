# Cryptographic Architecture & Security Specification

## 1. Security Model & Objectives

The application provides robust End-to-End Encryption (E2EE) and cryptographic authentication for all peer communications.

### Core Security Guarantees
- **Confidentiality**: Only intended recipient(s) can decrypt message contents or file chunks.
- **Authenticity & Integrity**: Every message is signed using `Ed25519` and authenticated via `AES-256-GCM` authentication tags.
- **Forward Secrecy**: Ephemeral X25519 keys are generated for each TCP session. Interception of identity long-term private keys does not allow decryption of past sessions.
- **Replay Protection**: Nonce tracking and monotonic 64-bit sequence counters prevent attacker message replay or re-ordering.

---

## 2. Cryptographic Primitives & Libraries

The system relies on industry-audited libraries (**libsodium** and **OpenSSL 3.0**):

| Cryptographic Need | Primitive / Algorithm | Library Provider | Key/Digest Size |
|---|---|---|---|
| **Identity Signing** | `Ed25519` | libsodium (`crypto_sign`) | 32-byte PubKey / 64-byte Sig |
| **Key Exchange (ECDH)** | `X25519` | libsodium (`crypto_kx` / `crypto_scalarmult`) | 32-byte Ephemeral Keys |
| **Symmetric Encryption** | `AES-256-GCM` | libsodium (`crypto_aead_aes256gcm`) | 32-byte Key / 12-byte Nonce / 16-byte Tag |
| **Key Derivation** | `HKDF-SHA256` | OpenSSL 3.0 (`EVP_KDF`) | Derived 64-byte key material |
| **Integrity & Hashing** | `SHA-256`, `SHA-512` | OpenSSL 3.0 (`EVP_Digest`) | 32-byte / 64-byte digest |
| **Node ID Generation** | `BLAKE2b-160` | libsodium (`crypto_generichash`) | 20-byte Node ID |
| **Secure Random Generation** | `randombytes_buf` | libsodium | Cryptographically secure CSPRNG |

---

## 3. Key Hierarchy & Derivation Pipeline

```
┌─────────────────────────────────────────────────────────────┐
│                 Long-Term Identity Key                      │
│                  Ed25519 Seed (32 Bytes)                    │
├──────────────────────────────┬──────────────────────────────┤
│    Ed25519 Identity PubKey   │   Ed25519 Identity SecKey    │
│          (32 Bytes)          │          (64 Bytes)          │
└──────────────┬───────────────┴──────────────────────────────┘
               │
               ▼ BLAKE2b Hash
┌──────────────────────────────┐
│       160-Bit NodeID         │
└──────────────────────────────┘

───────────────────────────────────────────────────────────────

┌─────────────────────────────────────────────────────────────┐
│                 Ephemeral Session Derivation                │
│                                                             │
│   Local Ephemeral X25519 Sec   Remote Ephemeral X25519 Pub  │
│          (32 Bytes)                    (32 Bytes)           │
└──────────────┬──────────────────────────────┬───────────────┘
               │                              │
               └──────────────┬───────────────┘
                              ▼ ECDH (X25519)
                   Raw Shared Secret (32 Bytes)
                              │
                              ▼ HKDF-SHA256(IKM, Salt, Info)
             ┌────────────────┴────────────────┐
             ▼                                 ▼
   AES-256 Send Key (32B)            AES-256 Recv Key (32B)
```

---

## 4. Replay Protection & AES-256-GCM Nonce Construction

AES-256-GCM requires a **unique 12-byte (96-bit) nonce** for every message encrypted under the same key. Re-using a nonce destroys GCM confidentiality and authenticity.

### Nonce Construction (12 Bytes)
```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                      Zeros (32 Bits / 4 Bytes)                |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|               Monotonic Counter High (32 Bits)                |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|               Monotonic Counter Low (32 Bits)                 |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

1. Each session maintains a 64-bit monotonic sequence counter (`send_nonce_counter`).
2. Prior to encrypting a frame, `send_nonce_counter` is incremented atomically.
3. The receiver verifies that inbound frames strictly match the expected counter (`recv_nonce_counter + 1`). Out-of-order or duplicate nonces are rejected.

---

## 5. Threat Model & Countermeasures

| Threat Vector | Mitigation Strategy |
|---|---|
| **Eavesdropping / Passive Interception** | Full payload encryption via AES-256-GCM. Wire traffic cannot be read by ISP or intermediate routers. |
| **Man-in-the-Middle (MitM) Attack** | Ephemeral handshake messages exchange Ed25519 identity signatures. Remote peer identity key is verified against Kademlia Node ID hash. |
| **Replay Attacks** | AES-256-GCM monotonic nonce verification + Protobuf Envelope timestamp window validation. |
| **Message Modification / Tampering** | AES-256-GCM 16-byte authentication tag verification. Modified bytes fail tag validation and are dropped. |
| **Compromise of Past History** | Ephemeral X25519 session keys are erased from memory when the connection closes. Past sessions cannot be decrypted even if long-term Ed25519 identity seed is compromised. |
