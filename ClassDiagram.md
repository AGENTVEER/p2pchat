# P2P Chat Application — Refactored LLD (v7)

---

## LLD Design Rules

> These rules govern every dependency and abstraction decision in this design.

- **NodeRuntime is the composition root.** All major services and infrastructure are wired explicitly by NodeBuilder.
- **Application services do not depend on SQLite implementations.** They depend on repository interfaces only.
- **Domain objects do not depend on networking.** `Message`, `Group`, `FileTransfer` are pure domain state.
- **Protocol layer does not contain business logic.** Handlers decode frames and delegate to service interfaces.
- **Connection owns transport + SecureSession + connection lifecycle** via `ConnectionStateMachine`.
- **PeerManager owns peer-level coordination** (discovery, connect, disconnect, online state).
- **MessagingService owns messaging use cases.** It delegates to `IDeliveryManager`; it does not touch transport directly.
- **DeliveryManager owns delivery state; DeliveryRouter owns delivery path selection.** Group chat message state tracks ACKs on a per-peer basis.
- **TransferManager owns file-transfer lifecycle** (chunking, ACK, sliding-window backpressure, reassembly). `FileTransfer` uses a chunk bitfield to track out-of-order chunks. FileService is the public API only.
- **KademliaService owns DHT-level operations.** KademliaProtocol handles connectionless datagrams directly via a global UDP socket. `DHTStorage` enforces strict per-peer storage quotas.
- **ICEAgent owns NAT traversal.** `IICEAgent.establish()` returns a fully hole-punched `ITransport` directly.
- **IConnectionListener is the boundary between connection infrastructure and protocol handling.** `MessageHandlerRegistry` dispatches valid frames to `TaskExecutor`.
- **Database Connection Pool** serializes concurrent SQLite writes from the `TaskExecutor` to prevent `SQLITE_BUSY` errors.
- **EventBus is for domain events only**, not general-purpose dependency injection.
- **Prefer composition over inheritance.**
- **Introduce interfaces only at genuine variation boundaries.**
- **Concurrency ownership is explicit** — see the Concurrency Ownership Summary at the end.

---

## 1. System / Composition Root

> `NodeBuilder` is the composition root. `NodeRuntime` explicitly owns all major services and shared infrastructure, including the global `TaskExecutor` and DHT `IDatagramSocket`. No service locator exists. `NodeAPI.eventBus()` returns `IEventSubscriber` so external consumers can only subscribe, not publish.

```mermaid
classDiagram
    direction TB

    class Config {
        +string bootstrapAddress
        +u16    bootstrapPort
        +string stunAddress
        +u16    stunPort
        +string turnAddress
        +u16    turnPort
        +string databasePath
        +u16[]  listenPorts
        +u32    maxConnections
        +validate() Result~void~
    }

    class NodeBuilder {
        -Config config
        +withBootstrap(addr, port) NodeBuilder
        +withStun(addr, port) NodeBuilder
        +withTurn(addr, port) NodeBuilder
        +withDatabase(path) NodeBuilder
        +withListenPort(port) NodeBuilder
        +build() Result~NodeRuntime~
    }

    class NodeRuntime {
        -IdentityService   identityService
        -ProfileService    profileService
        -PeerManager       peerManager
        -MessagingService  messagingService
        -GroupService      groupService
        -FileService       fileService
        -ConnectionManager connectionManager
        -KademliaService   kademliaService
        -EventBus          eventBus
        -TaskExecutor      taskExecutor
        -IDatagramSocket   dhtSocket
        +start() Result~void~
        +stop()  Result~void~
    }

    class NodeAPI {
        -NodeRuntime runtime
        +init(config : Config) Result~void~
        +start() Result~void~
        +stop()  Result~void~
        +sendMessage(peerId : PeerId, text : string) Result~MessageId~
        +sendGroupMessage(groupId : GroupId, text : string) Result~MessageId~
        +createGroup(name : string, members : PeerId[]) Result~GroupId~
        +addGroupMember(groupId : GroupId, peerId : PeerId) Result~void~
        +removeGroupMember(groupId : GroupId, peerId : PeerId) Result~void~
        +sendFile(peerId : PeerId, path : string) Result~TransferId~
        +acceptFileTransfer(id : TransferId) Result~void~
        +rejectFileTransfer(id : TransferId) Result~void~
        +cancelFileTransfer(id : TransferId) Result~void~
        +lookupPeer(peerId : PeerId) Result~PeerRecord~
        +ownIdentity() NodeIdentity
        +eventBus() IEventSubscriber
    }

    NodeBuilder --> Config
    NodeBuilder ..> NodeRuntime : creates
    NodeAPI --> NodeRuntime
```

---

## 2. Identity & Profile

> `IdentityService` strictly handles cryptography (`ISigner`) and the in-memory `KeyPair`. `ProfileService` handles the mutable user-facing `IdentityProfile`. `IIdentityRepository` returns the full `KeyPair` so the service can actually sign payloads. Private key material is encapsulated in `KeyPair` and never logged or serialized onto the wire.

```mermaid
classDiagram
    direction TB

    class NodeIdentity {
        +PeerId    peerId
        +PublicKey publicKey
    }

    class KeyPair {
        +NodeIdentity identity
        -bytes32      privateKey
        +sign(data : bytes) bytes64
    }

    class IdentityProfile {
        +string alias
    }

    class ISigner {
        <<interface>>
        +sign(data : bytes) bytes64
        +verify(data : bytes, sig : bytes64, pubKey : PublicKey) bool
    }

    class IdentityService {
        -KeyPair             keyPair
        -IIdentityRepository repo
        +loadOrCreate() Result~void~
        +sign(data : bytes) bytes64
        +verify(data : bytes, sig : bytes64, pubKey : PublicKey) bool
        +getIdentity() NodeIdentity
    }

    class ProfileService {
        -IdentityProfile    profile
        -IProfileRepository repo
        +loadOrCreate() Result~void~
        +updateAlias(alias : string) Result~void~
        +getProfile() IdentityProfile
    }

    class IIdentityRepository {
        <<interface>>
        +save(keys : KeyPair) Result~void~
        +load() Result~KeyPair~
        +exists() bool
    }

    class IProfileRepository {
        <<interface>>
        +save(profile : IdentityProfile) Result~void~
        +load() Result~IdentityProfile~
        +exists() bool
    }

    ISigner <|.. IdentityService
    IdentityService *-- KeyPair
    KeyPair *-- NodeIdentity
    IdentityService --> IIdentityRepository

    ProfileService *-- IdentityProfile
    ProfileService --> IProfileRepository
```

---

## 3. Peer Management

> `PeerManager` is the single entry point for all peer-level operations. It coordinates discovery (via `IPeerDiscovery`), persistence (via `IPeerRepository`), and connection lifecycle (via `ConnectionManager`).

```mermaid
classDiagram
    direction TB

    class PeerRecord {
        +PeerId         peerId
        +PublicKey      publicKey
        +string         alias
        +PeerEndpoint[] endpoints
        +Timestamp      lastSeen
    }

    class PeerEndpoint {
        +string    address
        +u16       port
        +Transport transport
    }

    class PeerManager {
        -IPeerRepository   peerRepo
        -IPeerDiscovery    discovery
        -ConnectionManager connectionManager
        +lookupPeer(peerId : PeerId) Result~PeerRecord~
        +discoverPeer(peerId : PeerId) Result~PeerRecord~
        +connectToPeer(peerId : PeerId) Result~void~
        +disconnectPeer(peerId : PeerId) void
        +isOnline(peerId : PeerId) bool
        +knownPeers() PeerRecord[]
    }

    class IPeerRepository {
        <<interface>>
        +save(rec : PeerRecord) Result~void~
        +getById(id : PeerId) Result~PeerRecord~
        +listAll() Result~PeerRecord[]~
        +deleteById(id : PeerId) Result~void~
        +incrementFailCount(id : PeerId) Result~void~
        +resetFailCount(id : PeerId) Result~void~
        +deleteStale(olderThanMs : i64) Result~int~
    }

    class IPeerDiscovery {
        <<interface>>
        +findPeer(peerId : PeerId) Result~PeerRecord~
    }

    PeerManager --> IPeerRepository
    PeerManager --> IPeerDiscovery
    PeerManager --> ConnectionManager
    PeerRecord  *-- PeerEndpoint
```

---

## 4. Connection Management

> `ConnectionManager` owns all active connections via `ConnectionPool` (thread-safe) and implements `IFrameSender`. It manages an array of `IServerTransport`s, enabling the node to listen on multiple protocols (e.g. TCP + QUIC) simultaneously. `Connection` drives the `REKEY` logic explicitly.

```mermaid
classDiagram
    direction TB

    class IConnectionListener {
        <<interface>>
        +onFrameReceived(peerId : PeerId, frame : Frame) void
        +onDisconnected(peerId : PeerId) void
        +onError(peerId : PeerId, error : Error) void
    }

    class IFrameSender {
        <<interface>>
        +send(peerId : PeerId, frame : Frame) Result~void~
    }

    class ConnectionManager {
        -ConnectionPool      pool
        -IConnectionFactory  factory
        -IServerTransport[]  serverTransports
        -IReconnectionPolicy reconnectPolicy
        -IConnectionListener listener
        +startListening(port : u16) Result~void~
        +connect(peerId : PeerId, endpoints : PeerEndpoint[]) Result~void~
        +disconnect(peerId : PeerId) void
        +send(peerId : PeerId, frame : Frame) Result~void~
        +getConnection(peerId : PeerId) Result~Connection~
        +isConnected(peerId : PeerId) bool
        +setListener(listener : IConnectionListener) void
    }

    class ConnectionPool {
        %% Thread-safe: mutex guards the PeerId->Connection map
        -map~PeerId, Connection~ connections
        -u32 maxConnections
        +add(peerId : PeerId, conn : Connection) Result~void~
        +get(peerId : PeerId) Result~Connection~
        +remove(peerId : PeerId) void
        +evict() void
        +activeCount() u32
    }

    class IConnectionFactory {
        <<interface>>
        +establish(peerId : PeerId, endpoints : PeerEndpoint[]) Result~Connection~
        +acceptInbound(transport : ITransport) Result~Connection~
    }

    class ConnectionFactory {
        -IICEAgent         iceAgent
        -ITransportFactory transportFactory
        -IHandshake        handshake
        +establish(peerId : PeerId, endpoints : PeerEndpoint[]) Result~Connection~
        +acceptInbound(transport : ITransport) Result~Connection~
    }

    class Connection {
        -PeerId                 peerId
        -ITransport             transport
        -SecureSession          session
        -ConnectionStateMachine stateMachine
        -IConnectionListener    listener
        +send(frame : Frame) Result~void~
        +setListener(listener : IConnectionListener) void
        +state() ConnectionState
        +close() void
        -onHeartbeatTimeout() void
        -performRekey() Result~void~
    }

    class ConnectionStateMachine {
        -ConnectionState current
        -map~StateEventKey, ConnectionState~ transitions
        +transition(event : ConnectionEvent) Result~void~
        +state() ConnectionState
        +canSend() bool
        +isTerminal() bool
        +validTransitions() ConnectionEvent[]
    }

    class IReconnectionPolicy {
        <<interface>>
        +delay(attempt : u32) Duration
        +shouldRetry(error : Error) bool
        +maxAttempts() u32
        +reset() void
    }

    class ExponentialBackoffPolicy
    class LinearBackoffPolicy

    IFrameSender         <|.. ConnectionManager
    IConnectionFactory   <|.. ConnectionFactory
    IReconnectionPolicy  <|.. ExponentialBackoffPolicy
    IReconnectionPolicy  <|.. LinearBackoffPolicy

    ConnectionManager *-- ConnectionPool
    ConnectionManager --> IConnectionFactory
    ConnectionManager --> IReconnectionPolicy
    ConnectionManager --> IConnectionListener

    Connection *-- ConnectionStateMachine
    Connection *-- SecureSession
    Connection --> IConnectionListener

    ConnectionFactory --> IICEAgent
    ConnectionFactory --> ITransportFactory
    ConnectionFactory --> IHandshake
```

---

## 5. Security / Handshake

> `Handshake` depends on `ISigner` to decouple security from identity management. `IKeyExchange` generates keys at construction time. `ICryptoProvider` is owned by `SecureSession`. `SecureSession` explicitly delegates transmission of `REKEY` frames to the owning `Connection`.

```mermaid
classDiagram
    direction TB

    class IHandshake {
        <<interface>>
        +perform(transport : ITransport, peerId : PeerId, role : HandshakeRole) Result~SecureSession~
    }

    class Handshake {
        -ISigner         signer
        -IKeyExchange    keyExchange
        -IKeyDerivation  keyDerivation
        +perform(transport : ITransport, peerId : PeerId, role : HandshakeRole) Result~SecureSession~
    }

    class IKeyExchange {
        <<interface>>
        +computeShared(peerPub : PublicKey) bytes32
        +getPublicKey() PublicKey
    }

    class X25519KeyExchange

    class IKeyDerivation {
        <<interface>>
        +derive(sharedSecret : bytes32, info : string) SessionKey
    }

    class HkdfKeyDerivation

    class ICryptoProvider {
        <<interface>>
        +encrypt(key : bytes32, nonce : bytes12, plaintext : bytes, aad : bytes) EncryptedPayload
        +decrypt(key : bytes32, nonce : bytes12, ciphertext : bytes, aad : bytes) Result~bytes~
    }

    class AesGcmCryptoProvider

    class SecureSession {
        -SessionId          sessionId
        -PeerId             peerId
        -SendCryptoState    sendState
        -ReceiveCryptoState recvState
        -ICryptoProvider    crypto
        +encrypt(plaintext : bytes) Result~EncryptedPayload~
        +decrypt(envelope : EncryptedPayload) Result~bytes~
        +generateNextKeyParams() Result~bytes~
        +applyRekey(params : bytes) void
    }

    class SendCryptoState {
        -SessionKey key
        -u64        sequence
        +nextSequence() u64
        +encrypt(plaintext : bytes, aad : bytes, crypto : ICryptoProvider) EncryptedPayload
        +rotateKey(newKey : SessionKey) void
    }

    class ReceiveCryptoState {
        -SessionKey   key
        -ReplayWindow replayWindow
        +decrypt(envelope : EncryptedPayload, aad : bytes, crypto : ICryptoProvider) Result~bytes~
        +rotateKey(newKey : SessionKey) void
    }

    class ReplayWindow {
        -u64 highestSeq
        -u64 windowBits
        +accept(sequence : u64) bool
        +advance(sequence : u64) void
    }

    class SessionKey {
        +bytes32 keyBytes
        +bytes4  noncePrefix
    }

    class EncryptedPayload {
        +bytes   ciphertext
        +bytes12 nonce
        +bytes16 authTag
    }

    IHandshake       <|.. Handshake
    IKeyExchange     <|.. X25519KeyExchange
    IKeyDerivation   <|.. HkdfKeyDerivation
    ICryptoProvider  <|.. AesGcmCryptoProvider

    Handshake --> ISigner
    Handshake --> IKeyExchange
    Handshake --> IKeyDerivation

    SecureSession *-- SendCryptoState
    SecureSession *-- ReceiveCryptoState
    SecureSession --> ICryptoProvider
    ReceiveCryptoState *-- ReplayWindow
    SendCryptoState    *-- SessionKey
    ReceiveCryptoState *-- SessionKey
```

---

## 6. Transport

> A single `ITransport` interface covers all connection-oriented transport types. `IServerTransport` listens for inbound peers. `IDatagramSocket` is a distinct interface for connectionless, globally bound UDP (used by Kademlia). Factory implements OCP.

```mermaid
classDiagram
    direction TB

    class ITransport {
        <<interface>>
        +connect(endpoint : PeerEndpoint) Result~void~
        +send(data : bytes) Result~void~
        +receive() Result~bytes~
        +close() void
    }

    class IServerTransport {
        <<interface>>
        +listen(port : u16) Result~void~
        +accept() Result~ITransport~
        +close() void
    }

    class IDatagramSocket {
        <<interface>>
        +bind(port : u16) Result~void~
        +sendTo(endpoint : PeerEndpoint, data : bytes) Result~void~
        +setDatagramListener(l : IDatagramListener) void
    }

    class IDatagramListener {
        <<interface>>
        +onDatagramReceived(endpoint : PeerEndpoint, data : bytes) void
    }

    class TcpTransport
    class UdpTransport
    class QuicTransport
    class GlobalUdpSocket
    class TcpServerTransport
    class QuicServerTransport

    ITransport       <|.. TcpTransport
    ITransport       <|.. UdpTransport
    ITransport       <|.. QuicTransport
    IServerTransport <|.. TcpServerTransport
    IServerTransport <|.. QuicServerTransport
    IDatagramSocket  <|.. GlobalUdpSocket

    class ITransportFactory {
        <<interface>>
        +create(endpoint : PeerEndpoint) Result~ITransport~
        +createServer(transportType : Transport) Result~IServerTransport~
    }

    class TransportFactory

    ITransportFactory <|.. TransportFactory
```

---

## 7. ICE / NAT Traversal

> ICE Agent logic strictly separates candidates, checklists, and connectivity checks. Crucially, `IICEAgent.establish()` returns an active `ITransport` directly upon successful hole-punching. The socket used to negotiate STUN/TURN is preserved and handed to the application, eliminating NAT ephemeral port reallocation errors.

```mermaid
classDiagram
    direction TB

    class IICEAgent {
        <<interface>>
        +gatherCandidates() Result~ICECandidate[]~
        +setRemoteCandidates(candidates : ICECandidate[]) void
        +establish() Result~ITransport~
    }

    class ICEAgent {
        -CandidateGatherer       gatherer
        -CandidatePairController pairController
        -ConnectivityChecker     checker
        -ICEStateMachine         stateMachine
        +gatherCandidates() Result~ICECandidate[]~
        +setRemoteCandidates(candidates : ICECandidate[]) void
        +establish() Result~ITransport~
    }

    class CandidateGatherer {
        -IICECandidateProvider[] providers
        +addProvider(p : IICECandidateProvider) void
        +gather() Result~ICECandidate[]~
    }

    class IICECandidateProvider {
        <<interface>>
        +gather() Result~ICECandidate[]~
    }

    class HostCandidateProvider
    class StunCandidateProvider
    class TurnCandidateProvider

    class CandidatePairController {
        -ICECheckList          checklist
        -ICandidatePrioritizer prioritizer
        +formPairs(local : ICECandidate[], remote : ICECandidate[]) void
        +selectBest() Result~ICECandidatePair~
    }

    class ConnectivityChecker {
        +check(pair : ICECandidatePair) Result~ITransport~
    }

    class ICEStateMachine {
        -ICERole       role
        -ICEAgentState current
        +transition(event : ICEEvent) void
        +state() ICEAgentState
    }

    class ICandidatePrioritizer {
        <<interface>>
        +prioritize(pairs : ICECandidatePair[]) ICECandidatePair[]
    }

    class DefaultPrioritizer
    class PreferRelayPrioritizer

    class ICECandidate {
        +string        address
        +u16           port
        +CandidateType type
        +string        transport
        +u32           priority
        +string        foundation
    }

    class ICECandidatePair {
        +ICECandidate       localCandidate
        +ICECandidate       remoteCandidate
        +CandidatePairState state
        +u64                priority
        +bool               nominated
    }

    class ICECheckList {
        -ICECandidatePair[] pairs
        +sortByPriority() void
        +next() ICECandidatePair
        +markSucceeded(pair : ICECandidatePair) void
        +markFailed(pair : ICECandidatePair) void
    }

    IICEAgent <|.. ICEAgent
    IICECandidateProvider  <|.. HostCandidateProvider
    IICECandidateProvider  <|.. StunCandidateProvider
    IICECandidateProvider  <|.. TurnCandidateProvider
    ICandidatePrioritizer  <|.. DefaultPrioritizer
    ICandidatePrioritizer  <|.. PreferRelayPrioritizer

    ICEAgent *-- CandidateGatherer
    ICEAgent *-- CandidatePairController
    ICEAgent *-- ConnectivityChecker
    ICEAgent *-- ICEStateMachine
    CandidateGatherer       o-- IICECandidateProvider
    CandidatePairController *-- ICECheckList
    CandidatePairController --> ICandidatePrioritizer
    ICECandidatePair        *-- "2" ICECandidate
    ICECheckList            *-- ICECandidatePair
```

---

## 8. Messaging / Conversation

> `MessagingService` delegates to `IDeliveryManager`. `IMessagingService` includes `handleTyping()`.

```mermaid
classDiagram
    direction TB

    class Conversation {
        +ConversationId conversationId
        +PeerId[]       participants
        +Timestamp      createdAt
        +MessageId      lastMessageId
    }

    class Message {
        +MessageId      messageId
        +ConversationId conversationId
        +PeerId         sender
        +MessageContent content
        +Timestamp      timestamp
    }

    class MessageContent {
        +string text
    }

    class MessageEnvelope {
        +MessageId      messageId
        +PeerId         sender
        +ConversationId conversationId
        +MessageType    type
        +Timestamp      timestamp
        +bytes          payload
    }

    class IMessagingService {
        <<interface>>
        +sendMessage(peerId : PeerId, text : string) Result~MessageId~
        +handleMessage(envelope : MessageEnvelope) void
        +handleTyping(convId : ConversationId, peerId : PeerId, isTyping : bool) void
    }

    class ITypingNotifier {
        <<interface>>
        +sendTyping(conversationId : ConversationId, isTyping : bool) void
    }

    class MessagingService {
        -IMessageRepository      messageRepo
        -IConversationRepository conversationRepo
        -IDeliveryManager        deliveryManager
        -EventBus                eventBus
        +sendMessage(peerId : PeerId, text : string) Result~MessageId~
        +handleMessage(envelope : MessageEnvelope) void
        +sendTyping(conversationId : ConversationId, isTyping : bool) void
        +handleTyping(convId : ConversationId, peerId : PeerId, isTyping : bool) void
    }

    class IMessageRepository {
        <<interface>>
        +save(msg : Message) Result~void~
        +getById(id : MessageId) Result~Message~
        +listByConversation(convId : ConversationId, limit : int, offset : int) Result~Message[]~
        +updateStatus(msgId : MessageId, peerId : PeerId, status : DeliveryState) Result~void~
        +deleteExpired(beforeMs : i64) Result~int~
    }

    class IConversationRepository {
        <<interface>>
        +save(conv : Conversation) Result~void~
        +getById(id : ConversationId) Result~Conversation~
        +findByParticipants(peers : PeerId[]) Result~Conversation~
        +listAll() Result~Conversation[]~
    }

    IMessagingService <|.. MessagingService
    ITypingNotifier   <|.. MessagingService

    MessagingService --> IMessageRepository
    MessagingService --> IConversationRepository
    MessagingService --> IDeliveryManager
    MessagingService --> EventBus

    Message *-- MessageContent
    Message --> Conversation
```

---

## 9. Delivery

> `IDeliveryManager` owns state; `DeliveryRouter` owns path selection. Strategies route envelopes by querying `ConnectionManager`. `DeliveryRecord` now correctly maps `PeerId -> DeliveryState` to robustly track group chat message delivery without dropping ACKs from multiple peers.

```mermaid
classDiagram
    direction TB

    class IDeliveryManager {
        <<interface>>
        +deliver(envelope : MessageEnvelope, targets : PeerId[]) Result~void~
        +handleAck(ack : Ack) void
    }

    class DeliveryManager {
        -DeliveryTracker tracker
        -DeliveryRouter  router
        +deliver(envelope : MessageEnvelope, targets : PeerId[]) Result~void~
        +handleAck(ack : Ack) void
    }

    class DeliveryRouter {
        -ConnectionManager    cm
        -IDeliveryStrategy    directStrategy
        -IDeliveryStrategy    relayStrategy
        -IOfflineMessageStore offlineStore
        +route(envelope : MessageEnvelope, peerId : PeerId) Result~void~
    }

    class DeliveryTracker {
        -map~MessageId, DeliveryRecord~ records
        +track(msgId : MessageId, targets : PeerId[]) void
        +ack(msgId : MessageId, peerId : PeerId, type : AckType) void
        +timeout(msgId : MessageId, peerId : PeerId) void
        +getRecord(msgId : MessageId) Result~DeliveryRecord~
    }

    class DeliveryRecord {
        +MessageId                     messageId
        -map~PeerId, DeliveryState~    peerStates
        +Timestamp                     updatedAt
        +transition(peerId : PeerId, next : DeliveryState) Result~void~
        +getState(peerId : PeerId) DeliveryState
    }

    class IDeliveryStrategy {
        <<interface>>
        +isAvailable(peerId : PeerId) bool
        +deliver(envelope : MessageEnvelope, peerId : PeerId) Result~void~
    }

    class DirectDeliveryStrategy {
        -ConnectionManager cm
        +isAvailable(peerId : PeerId) bool
        +deliver(envelope : MessageEnvelope, peerId : PeerId) Result~void~
    }

    class RelayDeliveryStrategy {
        -ConnectionManager cm
        +isAvailable(peerId : PeerId) bool
        +deliver(envelope : MessageEnvelope, peerId : PeerId) Result~void~
    }

    class IOfflineMessageStore {
        <<interface>>
        +store(envelope : MessageEnvelope) Result~void~
        +retrieve(peerId : PeerId) Result~MessageEnvelope[]~
        +delete(peerId : PeerId) Result~void~
        +deleteExpired(nowMs : i64) Result~int~
    }

    class Ack {
        +MessageId messageId
        +AckType   ackType
        +PeerId    sender
        +Timestamp timestamp
    }

    IDeliveryManager  <|.. DeliveryManager
    IDeliveryStrategy <|.. DirectDeliveryStrategy
    IDeliveryStrategy <|.. RelayDeliveryStrategy

    DeliveryManager *-- DeliveryTracker
    DeliveryManager *-- DeliveryRouter
    DeliveryTracker *-- DeliveryRecord

    DeliveryRouter --> IDeliveryStrategy
    DeliveryRouter --> IOfflineMessageStore
    DeliveryRouter --> ConnectionManager

    DirectDeliveryStrategy --> ConnectionManager
    RelayDeliveryStrategy  --> ConnectionManager
```

---

## 10. Group Chat

> `GroupService` leverages `IDeliveryManager` to distribute `GROUP_KEY_UPDATE` messages, maintaining offline-routing and ACK capabilities for critical keys. `GroupKeyManager` handles application-layer encryption for group payloads.

```mermaid
classDiagram
    direction TB

    class Group {
        +GroupId   groupId
        +string    name
        +PeerId    owner
        +int       keyVersion
    }

    class GroupMember {
        +PeerId    peerId
        +GroupRole role
        +Timestamp joinedAt
    }

    class GroupKey {
        +GroupId   groupId
        +bytes32   keyBytes
        +int       version
        +Timestamp createdAt
    }

    class IGroupService {
        <<interface>>
        +createGroup(name : string, members : PeerId[]) Result~GroupId~
        +sendMessage(groupId : GroupId, text : string) Result~MessageId~
        +addMember(groupId : GroupId, peerId : PeerId) Result~void~
        +removeMember(groupId : GroupId, peerId : PeerId) Result~void~
    }

    class GroupService {
        -IGroupRepository  groupRepo
        -GroupKeyManager   keyManager
        -IDeliveryManager  deliveryManager
        -IMessagingService messagingService
        -EventBus          eventBus
        +createGroup(name : string, members : PeerId[]) Result~GroupId~
        +sendMessage(groupId : GroupId, text : string) Result~MessageId~
        +addMember(groupId : GroupId, peerId : PeerId) Result~void~
        +removeMember(groupId : GroupId, peerId : PeerId) Result~void~
    }

    class GroupKeyManager {
        -IGroupKeyRepository keyRepo
        +create(groupId : GroupId) Result~GroupKey~
        +rotate(groupId : GroupId) Result~GroupKey~
        +current(groupId : GroupId) Result~GroupKey~
        +encryptPayload(groupId : GroupId, payload : bytes) Result~bytes~
        +decryptPayload(groupId : GroupId, ciphertext : bytes) Result~bytes~
    }

    class IGroupRepository {
        <<interface>>
        +save(grp : Group) Result~void~
        +getById(id : GroupId) Result~Group~
        +addMember(groupId : GroupId, member : GroupMember) Result~void~
        +removeMember(groupId : GroupId, peerId : PeerId) Result~void~
        +listMembers(groupId : GroupId) Result~GroupMember[]~
        +updateKeyVersion(groupId : GroupId, version : int) Result~void~
    }

    class IGroupKeyRepository {
        <<interface>>
        +save(key : GroupKey) Result~void~
        +getLatest(groupId : GroupId) Result~GroupKey~
        +listVersions(groupId : GroupId) Result~GroupKey[]~
    }

    IGroupService <|.. GroupService

    GroupService --> IGroupRepository
    GroupService --> GroupKeyManager
    GroupService --> IDeliveryManager
    GroupService --> IMessagingService
    GroupService --> EventBus

    GroupKeyManager --> IGroupKeyRepository
```

---

## 11. File Transfer

> `TransferManager` relies on `IFrameSender` (DIP) and explicitly models a `slidingWindow` to provide backpressure. `FileTransfer` uses `ChunkBitfield` instead of a single integer counter to properly track out-of-order chunk arrivals and resume partial transfers securely without data corruption.

```mermaid
classDiagram
    direction TB

    class FileTransfer {
        +TransferId        transferId
        +PeerId            peerId
        +string            fileName
        +u64               fileSize
        +u32               totalChunks
        +ChunkBitfield     chunkBitfield
        +u32               unackedChunks
        +string            sha256
        +TransferDirection direction
        -FileTransferStateMachine stateMachine
        +status() TransferStatus
        +canSendNextChunk() bool
        +isComplete() bool
    }

    class ChunkBitfield {
        -bytes bitmap
        +markReceived(index : u32) void
        +isReceived(index : u32) bool
        +countReceived() u32
        +serialize() bytes
        +deserialize(data : bytes) void
    }

    class FileTransferStateMachine {
        -TransferStatus current
        -map~TransferStateEventKey, TransferStatus~ transitions
        +transition(event : TransferEvent) Result~void~
        +state() TransferStatus
        +isTerminal() bool
    }

    class FileOffer {
        +TransferId transferId
        +string     fileName
        +u64        fileSize
        +u32        totalChunks
        +string     sha256
    }

    class FileChunk {
        +TransferId transferId
        +u32        index
        +bytes      data
        +string     sha256
    }

    class IFileService {
        <<interface>>
        +sendFile(peerId : PeerId, path : string) Result~TransferId~
        +acceptTransfer(id : TransferId) Result~void~
        +rejectTransfer(id : TransferId) Result~void~
        +cancel(id : TransferId) Result~void~
        +resume(id : TransferId) Result~void~
    }

    class IFileTransferReceiver {
        <<interface>>
        +handleOffer(offer : FileOffer) Result~void~
        +handleChunk(chunk : FileChunk) Result~void~
        +handleAck(transferId : TransferId, chunkIndex : u32) void
    }

    class FileService {
        -TransferManager transferManager
        -EventBus        eventBus
        +sendFile(peerId : PeerId, path : string) Result~TransferId~
        +acceptTransfer(id : TransferId) Result~void~
        +rejectTransfer(id : TransferId) Result~void~
        +cancel(id : TransferId) Result~void~
        +resume(id : TransferId) Result~void~
    }

    class TransferManager {
        -map~TransferId, FileTransfer~ active
        -u32                     maxInFlightChunks
        -IFileStorage            storage
        -IFileManager            fileManager
        -IChunker                chunker
        -IFrameSender            frameSender
        -IFileTransferRepository repo
        -TaskExecutor            executor
        +startSend(transfer : FileTransfer) Result~void~
        +handleOffer(offer : FileOffer) Result~void~
        +handleChunk(chunk : FileChunk) Result~void~
        +handleAck(transferId : TransferId, chunkIndex : u32) void
        +accept(transferId : TransferId) Result~void~
        +reject(transferId : TransferId) Result~void~
        +cancel(transferId : TransferId) void
        +resume(transferId : TransferId) Result~void~
        -enqueueChunkTasks(transfer : FileTransfer) void
    }

    class IFileStorage {
        <<interface>>
        +openRead(path : string) Result~IFileReader~
        +openWrite(path : string) Result~IFileWriter~
    }

    class IFileManager {
        <<interface>>
        +delete(path : string) Result~void~
    }

    class IFileReader {
        <<interface>>
        +read(offset : u64, size : u32) Result~bytes~
        +size() u64
    }

    class IFileWriter {
        <<interface>>
        +write(offset : u64, data : bytes) Result~void~
        +close() void
    }

    class IChunker {
        <<interface>>
        +chunkCount(size : u64) u32
        +readChunk(reader : IFileReader, index : u32) Result~bytes~
    }

    class FixedSizeChunker
    class AdaptiveChunker

    class IFileTransferRepository {
        <<interface>>
        +save(rec : FileTransfer) Result~void~
        +getById(id : TransferId) Result~FileTransfer~
        +updateBitfield(id : TransferId, bitfield : ChunkBitfield) Result~void~
        +updateStatus(id : TransferId, status : TransferStatus) Result~void~
        +listIncomplete() Result~FileTransfer[]~
    }

    class LocalFileStorage {
        %% Implements both IFileStorage and IFileManager
    }

    IFileService          <|.. FileService
    IFileTransferReceiver <|.. TransferManager
    IChunker              <|.. FixedSizeChunker
    IChunker              <|.. AdaptiveChunker
    IFileStorage          <|.. LocalFileStorage
    IFileManager          <|.. LocalFileStorage

    FileTransfer *-- FileTransferStateMachine
    FileTransfer *-- ChunkBitfield

    FileService  *-- TransferManager
    FileService  --> EventBus

    TransferManager --> IFileStorage
    TransferManager --> IFileManager
    TransferManager --> IChunker
    TransferManager --> IFrameSender
    TransferManager --> IFileTransferRepository
    TransferManager --> TaskExecutor

    IFileStorage ..> IFileReader : creates
    IFileStorage ..> IFileWriter : creates
```

---

## 12. DHT / Kademlia

> DHT protocol routes connectionless UDP packets directly from `IDatagramSocket`. It bypasses `MessageHandlerRegistry`. `KademliaProtocol` uses `ISigner` to sign outgoing datagrams and verify incoming ones (Eclipse Attack mitigation). `StorageQuotaManager` ensures the node's disk and RAM cannot be exhausted by malicious `STORE` RPCs.

```mermaid
classDiagram
    direction TB

    class IKademliaService {
        <<interface>>
        +joinNetwork(bootstrap : PeerEndpoint) Result~void~
        +findPeer(peerId : PeerId) Result~PeerRecord~
        +storePeer(record : PeerRecord) Result~void~
    }

    class KademliaService {
        -RoutingTable     routingTable
        -DHTStorage       storage
        -LookupService    lookup
        -KademliaProtocol protocol
        +joinNetwork(bootstrap : PeerEndpoint) Result~void~
        +findPeer(peerId : PeerId) Result~PeerRecord~
        +storePeer(record : PeerRecord) Result~void~
    }

    class RoutingTable {
        -KBucket[] buckets
        -PeerId    selfId
        +update(contact : Contact) void
        +closestK(target : PeerId, k : int) Contact[]
        +remove(peerId : PeerId) void
    }

    class KBucket {
        -Contact[]              contacts
        -IKBucketEvictionPolicy evictionPolicy
        +addOrUpdate(contact : Contact) void
        +remove(peerId : PeerId) void
        +closest() Contact[]
        +isFull() bool
    }

    class Contact {
        +PeerId         nodeId
        +PeerEndpoint[] endpoints
        +Timestamp      lastSeen
        +u8             failCount
    }

    class IKBucketEvictionPolicy {
        <<interface>>
        +selectEvictCandidate(contacts : Contact[]) Contact
    }

    class LruEvictionPolicy
    class LeastReliableEvictionPolicy

    class StorageQuotaManager {
        -u32 maxBytesPerPeer
        -u64 globalMaxBytes
        +canStore(peerId : PeerId, size : u32) bool
        +recordStored(peerId : PeerId, size : u32) void
        +recordEvicted(peerId : PeerId, size : u32) void
    }

    class DHTStorage {
        -map~PeerId, DHTRecord~ records
        -StorageQuotaManager    quotaManager
        -ISigner                signer
        +put(key : PeerId, record : DHTRecord) Result~void~
        +get(key : PeerId) Result~DHTRecord~
        +removeExpired() void
        -verifyPublisherSignature(record : DHTRecord) bool
    }

    class DHTRecord {
        +PeerId    key
        +bytes     payload
        +Timestamp storedAt
        +Timestamp expiresAt
        +bytes64   publisherSignature
        +isExpired() bool
    }

    class LookupService {
        -KademliaProtocol protocol
        -RoutingTable     routingTable
        +findNode(target : PeerId) Result~Contact[]~
        +findValue(key : PeerId) Result~DHTRecord~
    }

    class KademliaProtocol {
        -IDatagramSocket socket
        -ISigner         signer
        +ping(contact : Contact) Result~void~
        +findNode(contact : Contact, target : PeerId) Result~Contact[]~
        +findValue(contact : Contact, key : PeerId) Result~DHTRecord~
        +store(contact : Contact, record : DHTRecord) Result~void~
        +onDatagramReceived(endpoint : PeerEndpoint, data : bytes) void
        -signDatagram(payload : bytes) bytes64
        -verifyDatagram(data : bytes) bool
    }

    class IPeerDiscovery {
        <<interface>>
    }

    class IDatagramSocket {
        <<interface>>
    }
    
    class ISigner {
        <<interface>>
    }

    IKademliaService       <|.. KademliaService
    IPeerDiscovery         <|.. KademliaService
    IKBucketEvictionPolicy <|.. LruEvictionPolicy
    IKBucketEvictionPolicy <|.. LeastReliableEvictionPolicy

    KademliaService *-- RoutingTable
    KademliaService *-- DHTStorage
    KademliaService *-- LookupService
    KademliaService *-- KademliaProtocol

    RoutingTable    *-- KBucket
    KBucket         *-- Contact
    KBucket         --> IKBucketEvictionPolicy
    
    DHTStorage      *-- DHTRecord
    DHTStorage      *-- StorageQuotaManager
    DHTStorage      --> ISigner
    
    LookupService   --> KademliaProtocol
    LookupService   --> RoutingTable
    
    KademliaProtocol --> IDatagramSocket
    KademliaProtocol --> ISigner
```

---

## 13. Frame / Protocol Layer

> `Frame` explicitly accommodates cryptographic fields (`nonce`, `authTag`) so `BinaryFrameCodec` can correctly serialize `EncryptedPayload` onto the wire. `MessageHandlerRegistry` dispatches decoded frames to `TaskExecutor`.

```mermaid
classDiagram
    direction TB

    class FrameHeader {
        +u8          version
        +MessageType type
        +u32         payloadLength
        +u32         checksum
    }

    class Frame {
        +FrameHeader header
        +bytes       payload
        +bytes12     nonce
        +bytes16     authTag
    }

    class IFrameCodec {
        <<interface>>
        +encode(frame : Frame) Result~bytes~
        +decode(data : bytes) Result~Frame~
    }

    class BinaryFrameCodec {
        +encode(frame : Frame) Result~bytes~
        +decode(data : bytes) Result~Frame~
        +encodeHeader(header : FrameHeader) bytes
        +decodeHeader(data : bytes) Result~FrameHeader~
    }

    IFrameCodec <|.. BinaryFrameCodec
    Frame *-- FrameHeader

    class IConnectionListener {
        <<interface>>
    }

    class IMessageHandler {
        <<interface>>
        +handle(frame : Frame) Result~void~
    }

    class MessageHandlerRegistry {
        -map~MessageType, IMessageHandler~ handlers
        -TaskExecutor executor
        +register(type : MessageType, handler : IMessageHandler) void
        +dispatch(frame : Frame) Result~void~
        +onFrameReceived(peerId : PeerId, frame : Frame) void
        +onDisconnected(peerId : PeerId) void
        +onError(peerId : PeerId, error : Error) void
    }

    class ChatMessageHandler {
        -IMessagingService messaging
        +handle(frame : Frame) Result~void~
    }

    class GroupMessageHandler {
        -IGroupService groupService
        +handle(frame : Frame) Result~void~
    }

    class FileMessageHandler {
        -IFileTransferReceiver transferReceiver
        +handle(frame : Frame) Result~void~
    }

    class FileAckMessageHandler {
        -IFileTransferReceiver transferReceiver
        +handle(frame : Frame) Result~void~
    }

    class AckMessageHandler {
        -IDeliveryManager deliveryManager
        +handle(frame : Frame) Result~void~
    }

    class TypingMessageHandler {
        -IMessagingService messaging
        +handle(frame : Frame) Result~void~
    }

    class SystemMessageHandler {
        -ConnectionManager connectionManager
        +handle(frame : Frame) Result~void~
    }

    class TaskExecutor

    IConnectionListener <|.. MessageHandlerRegistry
    IMessageHandler <|.. ChatMessageHandler
    IMessageHandler <|.. GroupMessageHandler
    IMessageHandler <|.. FileMessageHandler
    IMessageHandler <|.. FileAckMessageHandler
    IMessageHandler <|.. AckMessageHandler
    IMessageHandler <|.. TypingMessageHandler
    IMessageHandler <|.. SystemMessageHandler

    MessageHandlerRegistry --> IMessageHandler
    MessageHandlerRegistry --> TaskExecutor
```

---

## 14. Event System

> `EventBus` dispatches domain events asynchronously via `TaskExecutor`.

```mermaid
classDiagram
    direction TB

    class DomainEvent {
        <<interface>>
        +timestamp() Timestamp
        +eventType() string
    }

    class PeerConnectedEvent {
        +PeerId    peerId
        +Timestamp timestamp
    }

    class PeerDisconnectedEvent {
        +PeerId    peerId
        +Timestamp timestamp
    }

    class MessageReceivedEvent {
        +Message   message
        +Timestamp timestamp
    }

    class MessageDeliveryUpdatedEvent {
        +MessageId    messageId
        +PeerId       peerId
        +DeliveryState state
        +Timestamp    timestamp
    }

    class FileTransferUpdatedEvent {
        +TransferId     transferId
        +TransferStatus status
        +u32            chunksDone
        +Timestamp      timestamp
    }

    class GroupKeyRotatedEvent {
        +GroupId   groupId
        +int       keyVersion
        +Timestamp timestamp
    }

    DomainEvent <|.. PeerConnectedEvent
    DomainEvent <|.. PeerDisconnectedEvent
    DomainEvent <|.. MessageReceivedEvent
    DomainEvent <|.. MessageDeliveryUpdatedEvent
    DomainEvent <|.. FileTransferUpdatedEvent
    DomainEvent <|.. GroupKeyRotatedEvent

    class EventHandler~T~ {
        <<interface>>
        +onEvent(event : T) void
    }

    class SubscriptionId {
        +u64 value
    }

    class IEventSubscriber {
        <<interface>>
        +subscribe~T~(handler : EventHandler~T~) SubscriptionId
        +unsubscribe(id : SubscriptionId) void
    }

    class EventBus {
        -map~string, EventHandler[]~ subscriptions
        -TaskExecutor executor
        +subscribe~T~(handler : EventHandler~T~) SubscriptionId
        +unsubscribe(id : SubscriptionId) void
        +publish~T~(event : T) void
    }

    class TaskExecutor {
        -u32 threadCount
        +submit(task : Callable) void
        +shutdown() void
    }

    IEventSubscriber <|.. EventBus

    EventBus *-- TaskExecutor
    EventBus --> EventHandler~T~
    EventBus ..> SubscriptionId
```

---

## 15. Persistence

> Repository interfaces belong to the domain layer. SQLite implementations are infrastructure. `NodeBuilder` creates `DatabaseConnectionPool` (or a multiplexed thread-safe connection) and injects it into all repositories to prevent `SQLITE_BUSY` errors during concurrent network dispatching.

```mermaid
classDiagram
    direction TB

    class DatabaseConnectionPool {
        -string dbPath
        -u32    poolSize
        +acquire() Result~DatabaseConnection~
        +release(conn : DatabaseConnection) void
        +applySchema() void
    }

    class DatabaseConnection {
        +execute(sql : string) Result~void~
        +query(sql : string) Result~Rows~
        +beginTransaction() void
        +commit() void
        +rollback() void
        +close() void
    }

    class IIdentityRepository {
        <<interface>>
        +save(keys : KeyPair) Result~void~
        +load() Result~KeyPair~
        +exists() bool
    }
    
    class IProfileRepository {
        <<interface>>
        +save(profile : IdentityProfile) Result~void~
        +load() Result~IdentityProfile~
        +exists() bool
    }

    class IPeerRepository {
        <<interface>>
        +save(rec : PeerRecord) Result~void~
        +getById(id : PeerId) Result~PeerRecord~
        +listAll() Result~PeerRecord[]~
        +deleteById(id : PeerId) Result~void~
        +incrementFailCount(id : PeerId) Result~void~
        +resetFailCount(id : PeerId) Result~void~
        +deleteStale(olderThanMs : i64) Result~int~
    }

    class IMessageRepository {
        <<interface>>
        +save(msg : Message) Result~void~
        +getById(id : MessageId) Result~Message~
        +listByConversation(convId : ConversationId, limit : int, offset : int) Result~Message[]~
        +updateStatus(msgId : MessageId, peerId : PeerId, status : DeliveryState) Result~void~
        +deleteExpired(beforeMs : i64) Result~int~
    }

    class IConversationRepository {
        <<interface>>
        +save(conv : Conversation) Result~void~
        +getById(id : ConversationId) Result~Conversation~
        +findByParticipants(peers : PeerId[]) Result~Conversation~
        +listAll() Result~Conversation[]~
    }

    class IGroupRepository {
        <<interface>>
        +save(grp : Group) Result~void~
        +getById(id : GroupId) Result~Group~
        +addMember(groupId : GroupId, member : GroupMember) Result~void~
        +removeMember(groupId : GroupId, peerId : PeerId) Result~void~
        +listMembers(groupId : GroupId) Result~GroupMember[]~
        +updateKeyVersion(groupId : GroupId, version : int) Result~void~
    }

    class IGroupKeyRepository {
        <<interface>>
        +save(key : GroupKey) Result~void~
        +getLatest(groupId : GroupId) Result~GroupKey~
        +listVersions(groupId : GroupId) Result~GroupKey[]~
    }

    class IFileTransferRepository {
        <<interface>>
        +save(rec : FileTransfer) Result~void~
        +getById(id : TransferId) Result~FileTransfer~
        +updateBitfield(id : TransferId, bitfield : ChunkBitfield) Result~void~
        +updateStatus(id : TransferId, status : TransferStatus) Result~void~
        +listIncomplete() Result~FileTransfer[]~
    }

    class IOfflineMessageStore {
        <<interface>>
        +store(envelope : MessageEnvelope) Result~void~
        +retrieve(peerId : PeerId) Result~MessageEnvelope[]~
        +delete(peerId : PeerId) Result~void~
        +deleteExpired(nowMs : i64) Result~int~
    }

    class SqliteIdentityRepository     { -DatabaseConnectionPool pool }
    class SqliteProfileRepository      { -DatabaseConnectionPool pool }
    class SqlitePeerRepository         { -DatabaseConnectionPool pool }
    class SqliteMessageRepository      { -DatabaseConnectionPool pool }
    class SqliteConversationRepository { -DatabaseConnectionPool pool }
    class SqliteGroupRepository        { -DatabaseConnectionPool pool }
    class SqliteGroupKeyRepository     { -DatabaseConnectionPool pool }
    class SqliteFileTransferRepository { -DatabaseConnectionPool pool }
    class SqliteOfflineMessageStore    { -DatabaseConnectionPool pool }

    IIdentityRepository     <|.. SqliteIdentityRepository
    IProfileRepository      <|.. SqliteProfileRepository
    IPeerRepository         <|.. SqlitePeerRepository
    IMessageRepository      <|.. SqliteMessageRepository
    IConversationRepository <|.. SqliteConversationRepository
    IGroupRepository        <|.. SqliteGroupRepository
    IGroupKeyRepository     <|.. SqliteGroupKeyRepository
    IFileTransferRepository <|.. SqliteFileTransferRepository
    IOfflineMessageStore    <|.. SqliteOfflineMessageStore

    SqliteIdentityRepository     o-- DatabaseConnectionPool
    SqliteProfileRepository      o-- DatabaseConnectionPool
    SqlitePeerRepository         o-- DatabaseConnectionPool
    SqliteMessageRepository      o-- DatabaseConnectionPool
    SqliteConversationRepository o-- DatabaseConnectionPool
    SqliteGroupRepository        o-- DatabaseConnectionPool
    SqliteGroupKeyRepository     o-- DatabaseConnectionPool
    SqliteFileTransferRepository o-- DatabaseConnectionPool
    SqliteOfflineMessageStore    o-- DatabaseConnectionPool
    
    DatabaseConnectionPool ..> DatabaseConnection : creates/manages
```

---

## 16. Shared Value Objects / Enums

> Pure value objects and enumerations. No dependencies on any other module.

```mermaid
classDiagram
    direction TB

    class PeerId {
        +bytes20 value
        +toHex() string
    }

    class MessageId {
        +bytes16 value
    }

    class GroupId {
        +bytes16 value
    }

    class ConversationId {
        +bytes16 value
    }

    class TransferId {
        +bytes16 value
    }

    class SessionId {
        +bytes16 value
    }

    class PublicKey {
        +bytes32 value
    }

    class Timestamp {
        +i64 epochMs
    }

    class ConnectionState {
        <<enumeration>>
        DISCONNECTED
        DISCOVERING
        CONNECTING
        HANDSHAKING
        CONNECTED
        CLOSING
        FAILED
    }

    class ConnectionEvent {
        <<enumeration>>
        CONNECT_REQUESTED
        ICE_ESTABLISHED
        HANDSHAKE_COMPLETE
        SEND_FAILED
        CLOSE_REQUESTED
        ERROR
    }

    class HandshakeRole {
        <<enumeration>>
        INITIATOR
        RESPONDER
    }

    class DeliveryState {
        <<enumeration>>
        PENDING
        SENDING
        SENT
        DELIVERED
        READ
        FAILED
        EXPIRED
    }

    class TransferStatus {
        <<enumeration>>
        PENDING
        ACTIVE
        PAUSED
        VERIFYING
        COMPLETE
        FAILED
        ABORTED
    }

    class TransferEvent {
        <<enumeration>>
        START
        PAUSE
        RESUME
        CHUNK_COMPLETE
        ALL_CHUNKS_DONE
        VERIFIED
        VERIFY_FAILED
        CANCEL
        ERROR
    }

    class TransferDirection {
        <<enumeration>>
        SEND
        RECEIVE
    }

    class MessageType {
        <<enumeration>>
        HANDSHAKE
        PING
        PONG
        CHAT
        GROUP
        FILE_OFFER
        FILE_CHUNK
        FILE_CHUNK_ACK
        ACK
        TYPING
        REKEY
    }

    class AckType {
        <<enumeration>>
        DELIVERED
        READ
    }

    class GroupRole {
        <<enumeration>>
        OWNER
        MEMBER
    }

    class CandidateType {
        <<enumeration>>
        HOST
        SERVER_REFLEXIVE
        PEER_REFLEXIVE
        RELAYED
    }

    class ICERole {
        <<enumeration>>
        CONTROLLING
        CONTROLLED
    }

    class CandidatePairState {
        <<enumeration>>
        FROZEN
        WAITING
        IN_PROGRESS
        SUCCEEDED
        FAILED
    }

    class ICEAgentState {
        <<enumeration>>
        NEW
        GATHERING
        CHECKING
        CONNECTED
        COMPLETED
        FAILED
        CLOSED
    }

    class ICEEvent {
        <<enumeration>>
        START_GATHERING
        GATHERING_COMPLETE
        CHECKING_STARTED
        PAIR_SUCCEEDED
        ALL_FAILED
        CLOSE
    }

    class DHTMessageType {
        <<enumeration>>
        PING
        PONG
        FIND_NODE
        FIND_NODE_RESP
        FIND_VALUE
        FIND_VALUE_RESP
        STORE
        STORE_ACK
    }

    class Transport {
        <<enumeration>>
        TCP
        UDP
        QUIC
    }
```

---

## Concurrency Ownership Summary

| Component | Synchronisation Contract |
|---|---|
| `ConnectionPool` | Internally synchronised — mutex guards the `PeerId → Connection` map |
| `SecureSession.SendCryptoState` | Per-session send mutex; sequence counter is thread-local to the send path |
| `SecureSession.ReceiveCryptoState` | Per-session receive mutex; `ReplayWindow` is exclusively owned by recv path |
| `DeliveryTracker` | Internally synchronised — mutex guards the `MessageId → DeliveryRecord` map |
| `FileTransfer` | Internally synchronised — explicitly owns a mutex to protect its state machine and `ChunkBitfield` against concurrently dispatched `FileChunk` packets |
| `TransferManager` | Internally synchronised — mutex guards the `TransferId → FileTransfer` map |
| `EventBus` | Subscription map is synchronised; dispatch is asynchronous via `TaskExecutor` |
| `TaskExecutor` | Owned by `NodeRuntime`. Thread pool with an internally synchronised work queue |
| `ConnectionManager` | Delegates all shared-state access to `ConnectionPool` |
| `RoutingTable` | Internally synchronised — concurrent DHT lookups and routing updates |
| `DHTStorage` | Internally synchronised — concurrent puts, gets, and expiry sweeps, bounds checking via `StorageQuotaManager` |
| `DatabaseConnectionPool` | Internally synchronised — ensures `SQLITE_BUSY` contention is resolved by assigning unique, isolated connections or multiplexing safe writes |
| `MessageHandlerRegistry`| Thread-safe listener registration; incoming frames are dispatched asynchronously to `TaskExecutor` |

---

## Change Log (v6 → v7)

| # | Issue | Change Applied |
|---|---|---|
| 1 | Group Chat Message ACKs | Updated `DeliveryRecord` to internally map `PeerId -> DeliveryState`, ensuring proper tracking of ACKs from multiple peers without dropping state for offline targets. |
| 2 | Sliding Window Data Corruption | Replaced `chunksDone` integer in `FileTransfer` with a `ChunkBitfield` capable of tracking out-of-order chunks sent concurrently by the backpressure sliding window. |
| 3 | DHT DoS Vector Exhaustion | Added `StorageQuotaManager` to `DHTStorage` and mandated signature verification in `KademliaProtocol` to prevent malicious nodes from consuming infinite disk/RAM via junk `STORE` RPCs. |
| 4 | SQLite Write Contention | Abstracted the singleton `Database` into a `DatabaseConnectionPool` to serialize and manage concurrent writes dispatched by the `TaskExecutor` thread pool, preventing `SQLITE_BUSY` crashes. |
