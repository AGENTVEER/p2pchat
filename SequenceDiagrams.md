# P2P Chat Application — Sequence Diagrams (v7)

> These diagrams visualize every critical control flow in the v7 architecture — from boot to shutdown, covering NAT traversal, encrypted messaging, group fanout, file transfers with backpressure, DHT security, session rekeying, and connection liveness.

---

## 1. Node Bootstrap & Multi-Protocol Listener Binding

Shows `NodeRuntime` initializing identity, binding TCP + QUIC server listeners, binding the global DHT UDP socket, and joining the Kademlia overlay network.

```mermaid
sequenceDiagram
    participant App as Application
    participant NB as NodeBuilder
    participant NR as NodeRuntime
    participant IdSvc as IdentityService
    participant Repo as SqliteIdentityRepository
    participant CM as ConnectionManager
    participant TF as TransportFactory
    participant DHT as KademliaService
    participant KP as KademliaProtocol

    App->>NB: build(config)
    NB->>NR: new NodeRuntime(config)

    rect rgb(20, 40, 60)
        note right of NR: Phase 1 — Crypto Identity
        NR->>IdSvc: loadOrCreate()
        IdSvc->>Repo: load()
        alt Keys exist
            Repo-->>IdSvc: KeyPair
        else First boot
            IdSvc->>IdSvc: generate Ed25519 KeyPair
            IdSvc->>Repo: save(KeyPair)
        end
        IdSvc-->>NR: ready
    end

    rect rgb(20, 60, 40)
        note right of NR: Phase 2 — Bind Server Listeners
        NR->>CM: startListening(config.listenPorts)
        loop For each port/protocol
            CM->>TF: createServer(TCP)
            TF-->>CM: TcpServerTransport
            CM->>TF: createServer(QUIC)
            TF-->>CM: QuicServerTransport
        end
        CM->>CM: spawn accept() loops per IServerTransport
    end

    rect rgb(40, 20, 60)
        note right of NR: Phase 3 — DHT Overlay Join
        NR->>DHT: joinNetwork(config.bootstrapEndpoint)
        DHT->>KP: ping(bootstrapContact)
        KP->>KP: GlobalUdpSocket.sendTo(signed PING)
        KP-->>DHT: bootstrapContact added to RoutingTable
        DHT->>DHT: LookupService.findNode(selfId) — populates K-Buckets
    end

    NR-->>NB: initialized
    NB-->>App: Result<NodeRuntime>
```

---

## 2. Inbound Connection Acceptance (Server Role)

When a remote peer initiates a connection to us, the `IServerTransport` accept loop hands the raw socket to `ConnectionFactory`, which performs a handshake in the RESPONDER role.

```mermaid
sequenceDiagram
    participant Remote as Remote Peer
    participant ST as TcpServerTransport
    participant CM as ConnectionManager
    participant CF as ConnectionFactory
    participant HS as Handshake
    participant Pool as ConnectionPool
    participant Reg as MessageHandlerRegistry

    Remote->>ST: TCP SYN → connect()
    ST->>ST: accept() → raw ITransport

    ST->>CM: new inbound ITransport
    CM->>CF: acceptInbound(transport)
    CF->>HS: perform(transport, UNKNOWN, RESPONDER)

    rect rgb(60, 40, 20)
        note right of HS: Mutual Authentication
        HS->>HS: receive peer's X25519 pubKey
        HS->>HS: IKeyExchange.computeShared()
        HS->>HS: ISigner.verify(peerIdentity)
        HS->>HS: IKeyDerivation.derive(SessionKey)
        HS-->>CF: SecureSession (peerId now known)
    end

    CF->>CF: new Connection(peerId, transport, session)
    CF-->>CM: Connection
    CM->>Pool: add(peerId, connection)
    CM->>CM: connection.setListener(MessageHandlerRegistry)
    CM->>CM: spawn connection read-loop
```

---

## 3. NAT Traversal & Outbound Connection (Client Role)

The full ICE → Handshake → Connection lifecycle. The hole-punched socket is directly reused.

```mermaid
sequenceDiagram
    participant PM as PeerManager
    participant CM as ConnectionManager
    participant CF as ConnectionFactory
    participant ICE as ICEAgent
    participant STUN as StunCandidateProvider
    participant CC as ConnectivityChecker
    participant HS as Handshake
    participant Sess as SecureSession
    participant Pool as ConnectionPool

    PM->>CM: connect(peerId, endpoints)
    CM->>CF: establish(peerId, endpoints)

    rect rgb(40, 20, 60)
        note right of CF: Phase 1 — ICE Negotiation
        CF->>ICE: gatherCandidates()
        ICE->>STUN: gather() → server-reflexive candidate
        ICE->>ICE: HostCandidateProvider.gather()
        ICE-->>CF: ICECandidate[]

        CF->>ICE: setRemoteCandidates(peerCandidates)
        CF->>ICE: establish()
        ICE->>ICE: CandidatePairController.formPairs()
        ICE->>ICE: CandidatePairController.selectBest()
        ICE->>CC: check(bestPair)
        CC-->>ICE: Result<ITransport>
        note over ICE: Socket is hole-punched. Same FD reused!
        ICE-->>CF: ITransport (live, bound socket)
    end

    rect rgb(60, 40, 20)
        note right of CF: Phase 2 — Cryptographic Handshake
        CF->>HS: perform(transport, peerId, INITIATOR)
        HS->>HS: X25519 key exchange
        HS->>HS: HKDF key derivation
        HS-->>CF: SecureSession
    end

    CF->>CF: new Connection(peerId, transport, session)
    CF-->>CM: Connection
    CM->>Pool: add(peerId, conn)
    CM-->>PM: Success
```

---

## 4. Sending a Direct Chat Message (Online Peer)

End-to-end flow: domain save → delivery routing → encryption → wire transmission.

```mermaid
sequenceDiagram
    participant App as NodeAPI
    participant Msg as MessagingService
    participant MRepo as SqliteMessageRepository
    participant DM as DeliveryManager
    participant DT as DeliveryTracker
    participant DR as DeliveryRouter
    participant DS as DirectDeliveryStrategy
    participant CM as ConnectionManager
    participant Conn as Connection
    participant Sess as SecureSession
    participant Trans as ITransport

    App->>Msg: sendMessage(peerId, "Hello")
    Msg->>Msg: create Message + MessageEnvelope
    Msg->>MRepo: save(message)
    Msg->>DM: deliver(envelope, [peerId])

    DM->>DT: track(msgId, [peerId])
    DM->>DR: route(envelope, peerId)

    DR->>DS: isAvailable(peerId)?
    DS-->>DR: true (peer connected)
    DR->>DS: deliver(envelope, peerId)
    DS->>CM: send(peerId, frame)
    CM->>Conn: send(frame)

    rect rgb(40, 20, 60)
        note right of Conn: Encryption
        Conn->>Sess: encrypt(plaintext)
        Sess->>Sess: SendCryptoState.encrypt(AES-GCM)
        Sess-->>Conn: EncryptedPayload
    end

    Conn->>Conn: BinaryFrameCodec.encode(frame + nonce + authTag)
    Conn->>Trans: send(ciphertext)
    Trans-->>Conn: success

    Msg-->>App: Result<MessageId>
```

---

## 5. Sending a Message to an Offline Peer (Offline Store)

When the peer is unreachable, the message is queued for later delivery.

```mermaid
sequenceDiagram
    participant App as NodeAPI
    participant Msg as MessagingService
    participant DM as DeliveryManager
    participant DT as DeliveryTracker
    participant DR as DeliveryRouter
    participant DS as DirectDeliveryStrategy
    participant RS as RelayDeliveryStrategy
    participant OMS as SqliteOfflineMessageStore

    App->>Msg: sendMessage(peerId, "Are you there?")
    Msg->>DM: deliver(envelope, [peerId])
    DM->>DT: track(msgId, [peerId])
    DM->>DR: route(envelope, peerId)

    DR->>DS: isAvailable(peerId)?
    DS-->>DR: false
    DR->>RS: isAvailable(peerId)?
    RS-->>DR: false (no relay path)

    rect rgb(60, 20, 20)
        note right of DR: All strategies exhausted
        DR->>OMS: store(envelope)
        OMS-->>DR: stored (will retry when peer reconnects)
    end

    DM->>DT: timeout(msgId, peerId)
```

---

## 6. Receiving an Inbound Chat Message (Frame Dispatch)

Shows how the network I/O thread stays unblocked by offloading frame processing to `TaskExecutor`.

```mermaid
sequenceDiagram
    participant Trans as ITransport
    participant Conn as Connection
    participant Sess as SecureSession
    participant Codec as BinaryFrameCodec
    participant Reg as MessageHandlerRegistry
    participant Exec as TaskExecutor
    participant Handler as ChatMessageHandler
    participant Msg as MessagingService
    participant Repo as SqliteMessageRepository
    participant Bus as EventBus

    Trans->>Conn: receive(ciphertext)

    rect rgb(40, 20, 60)
        note right of Conn: Decryption + Decode
        Conn->>Sess: decrypt(EncryptedPayload)
        Sess->>Sess: ReceiveCryptoState.decrypt()
        Sess->>Sess: ReplayWindow.accept(seq)?
        Sess-->>Conn: plaintext
        Conn->>Codec: decode(plaintext)
        Codec-->>Conn: Frame(CHAT)
    end

    Conn->>Reg: onFrameReceived(peerId, frame)

    rect rgb(20, 60, 40)
        note right of Reg: Offload to thread pool
        Reg->>Exec: submit(dispatch(CHAT, frame))
        Reg-->>Conn: returns immediately (I/O thread free)
    end

    Exec->>Handler: handle(frame)
    Handler->>Msg: handleMessage(envelope)
    Msg->>Repo: save(message)
    Msg->>Bus: publish(MessageReceivedEvent)
    Bus->>Exec: submit(notify subscribers)
```

---

## 7. Group Chat Message Fanout (Multi-Peer Delivery)

Demonstrates how a single group message is encrypted with the group key, then routed independently to each member with per-peer ACK tracking.

```mermaid
sequenceDiagram
    participant App as NodeAPI
    participant GS as GroupService
    participant GKM as GroupKeyManager
    participant GRepo as SqliteGroupRepository
    participant DM as DeliveryManager
    participant DT as DeliveryTracker
    participant DR as DeliveryRouter
    participant CM as ConnectionManager

    App->>GS: sendMessage(groupId, "Hey everyone!")
    GS->>GRepo: listMembers(groupId)
    GRepo-->>GS: [PeerA, PeerB, PeerC]

    rect rgb(40, 20, 60)
        note right of GS: Group-layer encryption
        GS->>GKM: current(groupId)
        GKM-->>GS: GroupKey(v3)
        GS->>GKM: encryptPayload(groupId, plaintext)
        GKM-->>GS: groupCiphertext
    end

    GS->>GS: create MessageEnvelope(GROUP, groupCiphertext)
    GS->>DM: deliver(envelope, [PeerA, PeerB, PeerC])

    DM->>DT: track(msgId, [PeerA, PeerB, PeerC])
    note over DT: DeliveryRecord.peerStates = {A:PENDING, B:PENDING, C:PENDING}

    par Route to each member independently
        DM->>DR: route(envelope, PeerA)
        DR->>CM: send(PeerA, frame)
    and
        DM->>DR: route(envelope, PeerB)
        DR->>CM: send(PeerB, frame)
    and
        DM->>DR: route(envelope, PeerC)
        note over DR: PeerC offline → SqliteOfflineMessageStore.store()
    end
```

---

## 8. Group Message ACK Reception (Per-Peer State Transition)

Shows how individual ACKs from group members update the per-peer delivery map without corrupting other members' state.

```mermaid
sequenceDiagram
    participant Reg as MessageHandlerRegistry
    participant AckH as AckMessageHandler
    participant DM as DeliveryManager
    participant DT as DeliveryTracker
    participant Bus as EventBus
    participant App as Application

    Reg->>AckH: handle(ACK frame from PeerA)
    AckH->>DM: handleAck(Ack{msgId, DELIVERED, PeerA})

    DM->>DT: ack(msgId, PeerA, DELIVERED)
    note over DT: peerStates = {A:DELIVERED, B:PENDING, C:PENDING}
    DM->>Bus: publish(MessageDeliveryUpdatedEvent{msgId, PeerA, DELIVERED})

    note over DT: Later...

    Reg->>AckH: handle(ACK frame from PeerB)
    AckH->>DM: handleAck(Ack{msgId, READ, PeerB})

    DM->>DT: ack(msgId, PeerB, READ)
    note over DT: peerStates = {A:DELIVERED, B:READ, C:PENDING}
    DM->>Bus: publish(MessageDeliveryUpdatedEvent{msgId, PeerB, READ})

    Bus->>App: onEvent() — UI shows ✓✓ for PeerB
```

---

## 9. File Transfer with Sliding Window Backpressure

Full lifecycle: offer → accept → chunk pump → out-of-order ACKs → bitfield update → completion.

```mermaid
sequenceDiagram
    participant App as NodeAPI
    participant FS as FileService
    participant TM as TransferManager
    participant Exec as TaskExecutor
    participant CM as ConnectionManager
    participant Repo as SqliteFileTransferRepository

    App->>FS: sendFile(peerId, "/photos/large.zip")
    FS->>TM: startSend(FileTransfer)
    TM->>CM: send(peerId, FILE_OFFER frame)

    note over TM, CM: ... Peer accepts ...

    TM->>TM: State → ACTIVE

    rect rgb(20, 60, 40)
        note right of TM: Sliding Window Pump (maxInFlight=50)
        TM->>TM: enqueueChunkTasks(transfer)
        loop While unackedChunks < 50
            TM->>Exec: submit(readChunk(idx) + send)
            TM->>TM: unackedChunks++
        end
        note over TM: Window full — pump stops, no more disk reads
    end

    Exec->>CM: send(peerId, FILE_CHUNK[0])
    Exec->>CM: send(peerId, FILE_CHUNK[1])
    Exec->>CM: send(peerId, FILE_CHUNK[2])

    note over TM: Network delay...

    rect rgb(60, 40, 20)
        note right of TM: ACKs arrive out of order
        CM->>TM: handleAck(transferId, chunkIdx=1)
        TM->>TM: ChunkBitfield.markReceived(1)
        TM->>TM: unackedChunks--
        TM->>TM: enqueueChunkTasks() — pump resumes

        CM->>TM: handleAck(transferId, chunkIdx=0)
        TM->>TM: ChunkBitfield.markReceived(0)
        TM->>TM: unackedChunks--

        note over TM: Chunk 2 dropped (no ACK) → will be retransmitted
    end

    TM->>Repo: updateBitfield(transferId, bitfield)

    note over TM: All chunks ACKed → VERIFYING → COMPLETE
```

---

## 10. File Transfer Resume After Crash

Shows how the `ChunkBitfield` persisted in SQLite enables resumption without retransmitting completed chunks.

```mermaid
sequenceDiagram
    participant NR as NodeRuntime
    participant TM as TransferManager
    participant Repo as SqliteFileTransferRepository
    participant CM as ConnectionManager

    NR->>TM: on startup — check for incomplete transfers
    TM->>Repo: listIncomplete()
    Repo-->>TM: [FileTransfer{id=X, status=ACTIVE, bitfield=[11101001...]}]

    TM->>TM: deserialize ChunkBitfield
    note over TM: Chunks 0,1,2,4 received. Missing: 3,5,6,7,...

    TM->>CM: send(peerId, FILE_OFFER with resumeFrom=bitfield)

    rect rgb(20, 60, 40)
        note right of TM: Pump only missing chunks
        loop For each index where bitfield[i] == 0
            TM->>CM: send(peerId, FILE_CHUNK[i])
        end
    end
```

---

## 11. Session Rekeying (Cryptographic Volume Bound)

`Connection` owns the rekey protocol: it transmits the `REKEY` frame before swapping keys, preventing desynchronization.

```mermaid
sequenceDiagram
    participant Conn as Connection
    participant Sess as SecureSession
    participant Send as SendCryptoState
    participant Trans as ITransport
    participant Remote as Remote Peer

    note over Conn: SendCryptoState.sequence approaching 2^32 limit

    Conn->>Conn: performRekey()

    rect rgb(40, 20, 60)
        note right of Conn: Step 1 — Generate new key material
        Conn->>Sess: generateNextKeyParams()
        Sess->>Sess: HKDF(currentKey, "rekey") → newSessionKey
        Sess-->>Conn: rekeyPayload (bytes)
    end

    rect rgb(60, 40, 20)
        note right of Conn: Step 2 — Transmit REKEY frame (still using OLD key)
        Conn->>Sess: encrypt(rekeyPayload)
        note over Sess: Encrypted with current key — receiver can decrypt
        Conn->>Trans: send(REKEY frame)
        Trans-->>Remote: REKEY frame arrives
    end

    rect rgb(20, 60, 40)
        note right of Conn: Step 3 — Swap keys AFTER transmission
        Conn->>Sess: applyRekey(rekeyPayload)
        Sess->>Send: rotateKey(newSessionKey)
        note over Send: sequence reset to 0, new key active
    end

    note over Remote: Remote receives REKEY, applies same HKDF derivation
```

---

## 12. Connection Heartbeat & Ghost Detection (PING/PONG)

Demonstrates how NAT mapping expiry is detected and ghost connections are reaped.

```mermaid
sequenceDiagram
    participant Conn as Connection
    participant SM as ConnectionStateMachine
    participant Sess as SecureSession
    participant Trans as ITransport
    participant Remote as Remote Peer

    loop Every 30 seconds
        Conn->>Sess: encrypt(PING payload)
        Conn->>Trans: send(PING frame)

        alt PONG received within 10s
            Trans->>Conn: receive(PONG)
            Conn->>Conn: reset heartbeat timer
        else Timeout — no PONG
            Conn->>Conn: onHeartbeatTimeout()
            Conn->>SM: transition(ERROR)
            SM-->>Conn: state = FAILED
            note over Conn: Connection is a ghost — NAT mapping expired
            Conn->>Conn: close()
            Conn->>Conn: listener.onDisconnected(peerId)
        end
    end
```

---

## 13. DHT Lookup with Eclipse Attack Prevention

Shows how incoming UDP datagrams are cryptographically validated before touching the `RoutingTable`.

```mermaid
sequenceDiagram
    participant Socket as GlobalUdpSocket
    participant KP as KademliaProtocol
    participant Signer as ISigner
    participant RT as RoutingTable
    participant Lookup as LookupService

    Socket->>KP: onDatagramReceived(endpoint, bytes)
    KP->>KP: parse DHTDatagram(type, payload, signature, pubKey)

    rect rgb(60, 20, 20)
        note right of KP: Cryptographic Verification
        KP->>Signer: verify(payload, signature, claimedPubKey)
        alt Signature INVALID
            KP->>KP: drop packet — Eclipse attack blocked
        else Signature VALID
            KP->>RT: update(Contact{endpoint, peerId})
        end
    end

    alt FIND_NODE request
        KP->>Lookup: closestK(targetId)
        Lookup->>RT: closestK(targetId, 20)
        RT-->>Lookup: Contact[]
        Lookup-->>KP: Contact[]
        KP->>KP: signDatagram(responsePayload)
        KP->>Socket: sendTo(endpoint, signedResponse)
    end
```

---

## 14. DHT STORE with Quota Enforcement

Prevents malicious nodes from exhausting the node's storage via unbounded `STORE` RPCs.

```mermaid
sequenceDiagram
    participant KP as KademliaProtocol
    participant Signer as ISigner
    participant DS as DHTStorage
    participant QM as StorageQuotaManager

    KP->>KP: onDatagramReceived(STORE request)
    KP->>Signer: verify(record.publisherSignature)

    alt Signature invalid
        KP->>KP: drop — untrusted publisher
    else Signature valid
        KP->>DS: put(key, record)

        DS->>DS: verifyPublisherSignature(record)
        DS->>QM: canStore(publisherPeerId, record.size)?

        alt Quota exceeded
            QM-->>DS: false
            DS-->>KP: Result::Error(QUOTA_EXCEEDED)
        else Within quota
            QM-->>DS: true
            DS->>DS: records.insert(key, record)
            DS->>QM: recordStored(publisherPeerId, record.size)
            DS-->>KP: Result::Ok
            KP->>KP: send STORE_ACK
        end
    end
```

---

## 15. Graceful Node Shutdown

Ensures all connections are drained, file transfers are persisted, and the database is safely closed.

```mermaid
sequenceDiagram
    participant App as Application
    participant NR as NodeRuntime
    participant CM as ConnectionManager
    participant Pool as ConnectionPool
    participant TM as TransferManager
    participant Repo as SqliteFileTransferRepository
    participant Exec as TaskExecutor
    participant DB as DatabaseConnectionPool

    App->>NR: stop()

    rect rgb(60, 20, 20)
        note right of NR: Phase 1 — Persist in-flight state
        NR->>TM: cancel all active transfers
        TM->>Repo: updateBitfield(each active transfer)
        TM->>Repo: updateStatus(PAUSED)
    end

    rect rgb(60, 40, 20)
        note right of NR: Phase 2 — Drain connections
        NR->>CM: disconnect all peers
        CM->>Pool: for each connection → send CLOSE, close()
        Pool->>Pool: clear()
        CM->>CM: close all IServerTransport listeners
    end

    rect rgb(40, 20, 60)
        note right of NR: Phase 3 — Shutdown infrastructure
        NR->>Exec: shutdown()
        note over Exec: Drain work queue, join all threads
        NR->>DB: close all pooled connections
    end

    NR-->>App: stopped
```
