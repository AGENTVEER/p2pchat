# Protocol & Wire Specification

## 1. Binary Frame Specification

All TCP traffic in the application is framed using a strict **Length-Prefixed Binary Protocol**.

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                       Payload Length (32)                     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|   Flags (8)   |  Version (8)  |          Reserved (16)        |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                                                               |
+                         Payload Bytes                         +
|                              ...                              |
```

### 1.1 Header Field Definitions
- **Payload Length (32 bits / 4 bytes)**: Big-endian unsigned integer representing the byte length of the payload following the 8-byte header. Max payload size: **64 MB** (`67,108,864` bytes).
- **Flags (8 bits / 1 byte)**:
  - `0x01` (`FLAG_COMPRESSED`): Payload is compressed using zlib deflate algorithm.
  - `0x02` (`FLAG_ENCRYPTED`): Payload has transport-layer encryption applied.
  - `0x04` (`FLAG_LAST_FRAG`): Marks final chunk in fragmented payload.
- **Version (8 bits / 1 byte)**: Wire protocol version. Current version: `1` (`0x01`).
- **Reserved (16 bits / 2 bytes)**: Reserved for future extensions (must be `0x0000`).

---

## 2. Protobuf Envelope & Payload Types

Every wire payload (after frame header decoding and zlib decompression) is a serialized `p2p.Envelope` Google Protocol Buffer message defined in `proto/p2p.proto`.

### Envelope Structure
```protobuf
message Envelope {
    uint32  version        = 1;
    uint64  message_id     = 2;
    int64   timestamp_ms   = 3;
    NodeId  sender_id      = 4;
    bytes   signature      = 5;

    oneof payload {
        HandshakeRequest      handshake_req  = 10;
        HandshakeResponse     handshake_resp = 11;
        Ping                  ping           = 12;
        Pong                  pong           = 13;
        FindNodeRequest       find_node_req  = 14;
        FindNodeResponse      find_node_resp = 15;
        FindValueRequest      find_val_req   = 16;
        FindValueResponse     find_val_resp  = 17;
        StoreRequest          store_req      = 18;
        StoreResponse         store_resp     = 19;
        ChatMessage           chat_msg       = 20;
        GroupMessage          group_msg      = 21;
        PresenceUpdate        presence       = 22;
        FileTransferRequest   file_req       = 23;
        FileTransferChunk     file_chunk     = 24;
        FileTransferAck       file_ack       = 25;
        AckMessage            ack            = 26;
        ErrorMessage          error          = 27;
        Heartbeat             heartbeat      = 28;
        EncryptionNegotiation enc_neg        = 29;
        TypingIndicator       typing         = 30;
        ReadReceipt           read_receipt   = 31;
        GroupMembershipUpdate group_mem      = 32;
        OfflineMessageStore   offline_store  = 33;
    }
}
```

---

## 3. Protocol Message Flows & Sequence Diagrams

### 3.1 Handshake & Key Exchange Sequence

Before exchanging chat or DHT messages, two peers establish identity and derive symmetric session keys.

```mermaid
sequenceDiagram
    autonumber
    participant Peer A (Initiator)
    participant Peer B (Responder)

    Note over Peer A: Generate Ephemeral X25519 Key (eA_sec, eA_pub)<br/>Generate Nonce nA (24 bytes)
    Peer A->>Peer B: Frame(HandshakeRequest: ed25519_pub_A, eA_pub, nA)
    
    Note over Peer B: Verify Protocol Version<br/>Generate Ephemeral X25519 Key (eB_sec, eB_pub)<br/>Generate Nonce nB (24 bytes)<br/>Derive Session Keys via HKDF(X25519(eB_sec, eA_pub), nA, nB)
    Peer B->>Peer A: Frame(HandshakeResponse: ed25519_pub_B, eB_pub, nB, Accepted=True)

    Note over Peer A: Derive Session Keys via HKDF(X25519(eA_sec, eB_pub), nA, nB)
    Note over Peer A,Peer B: Bi-directional AES-256-GCM Session Established
```

---

### 3.2 Private Message Delivery Sequence

```mermaid
sequenceDiagram
    autonumber
    participant Alice
    participant ConnectionManager
    participant Bob

    Alice->>ConnectionManager: send_private(recipient=Bob, text="Hello")
    alt Direct TCP Connection Exists
        ConnectionManager->>Bob: Frame(ChatMessage: ciphertext, nonce, message_id)
        Bob-->>Alice: Frame(AckMessage: message_id, status=DELIVERED)
    else Connection Closed
        ConnectionManager->>Bob: Dial & Perform Handshake
        ConnectionManager->>Bob: Frame(ChatMessage: ciphertext, nonce, message_id)
        Bob-->>Alice: Frame(AckMessage: message_id, status=DELIVERED)
    end
```

---

### 3.3 Chunked File Transfer Sequence

```mermaid
sequenceDiagram
    autonumber
    participant Sender
    participant Receiver

    Note over Sender: Generate File AES-256 Key & Nonce<br/>Calculate Full File SHA-256
    Sender->>Receiver: Envelope(FileTransferRequest: filename, size, chunk_count, sha256)
    
    loop For each 64 KB Chunk (0..N-1)
        Note over Sender: Encrypt Chunk with File Key
        Sender->>Receiver: Envelope(FileTransferChunk: index, encrypted_data, chunk_hash)
        Receiver-->>Sender: Envelope(FileTransferAck: index, ok=true)
    end

    Note over Receiver: Reassemble File<br/>Verify Full File SHA-256 Hash
    Receiver-->>Sender: Envelope(FileTransferAck: index=N-1, state=COMPLETED)
```
