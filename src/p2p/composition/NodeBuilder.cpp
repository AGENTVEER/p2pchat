// src/p2p/composition/NodeBuilder.cpp

#include "p2p/composition/NodeBuilder.hpp"
#include "p2p/application/dht/KademliaProtocol.hpp"
#include "p2p/application/dht/LookupService.hpp"
#include "p2p/application/dht/LruEvictionPolicy.hpp"
#include "p2p/application/dht/RoutingTable.hpp"
#include "p2p/application/dht/StorageQuotaManager.hpp"
#include "p2p/application/dht/DHTStorage.hpp"
#include "p2p/application/delivery/DeliveryManager.hpp"
#include "p2p/application/delivery/DeliveryRouter.hpp"
#include "p2p/application/delivery/DeliveryTracker.hpp"
#include "p2p/application/delivery/DirectDeliveryStrategy.hpp"
#include "p2p/application/group/GroupKeyManager.hpp"
#include "p2p/infrastructure/crypto/SodiumCryptoProvider.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyDerivation.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyExchange.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionFactory.hpp"
#include "p2p/infrastructure/networking/connection/ExponentialBackoffPolicy.hpp"
#include "p2p/infrastructure/networking/GlobalUdpSocket.hpp"

#include <sodium.h>
#include <spdlog/spdlog.h>

namespace p2p {

NodeBuilder& NodeBuilder::withConfig(NodeConfig config) noexcept {
    config_ = std::move(config);
    return *this;
}

Result<NodeComponents> NodeBuilder::build() {
    if (sodium_init() < 0) {
        return std::unexpected(Error::make(ErrorCode::CryptoInitFailed, "libsodium initialization failed"));
    }

    NodeComponents c;

    // ── Database Pool ─────────────────────────────────────────────────────────
    c.dbPool = std::make_shared<DatabaseConnectionPool>(config_.dbPath, 8);
    auto dbInitRes = c.dbPool->initialize();
    if (!dbInitRes.has_value()) return std::unexpected(dbInitRes.error());

    // ── Task Executor & Event Bus ─────────────────────────────────────────────
    c.executor = std::make_shared<TaskExecutor>(config_.threadCount);
    c.eventBus = std::make_shared<EventBus>(c.executor);

    // ── Persistence Repositories ──────────────────────────────────────────────
    c.identityRepo     = std::make_shared<SqliteIdentityRepository>(c.dbPool);
    c.profileRepo      = std::make_shared<SqliteProfileRepository>(c.dbPool);
    c.peerRepo         = std::make_shared<SqlitePeerRepository>(c.dbPool);
    c.messageRepo      = std::make_shared<SqliteMessageRepository>(c.dbPool);
    c.conversationRepo = std::make_shared<SqliteConversationRepository>(c.dbPool);
    c.groupRepo        = std::make_shared<SqliteGroupRepository>(c.dbPool);
    c.groupKeyRepo     = std::make_shared<SqliteGroupKeyRepository>(c.dbPool);
    c.fileTransferRepo = std::make_shared<SqliteFileTransferRepository>(c.dbPool);
    c.offlineStore     = std::make_shared<SqliteOfflineMessageStore>(c.dbPool);

    // ── Identity & Profile ────────────────────────────────────────────────────
    c.signer           = std::make_shared<SodiumSigner>();
    c.identityService  = std::make_shared<IdentityService>(c.identityRepo, c.signer);
    c.profileService   = std::make_shared<ProfileService>(c.profileRepo);

    auto identRes = c.identityService->initialize();
    if (!identRes.has_value()) return std::unexpected(identRes.error());

    const PeerId selfId = identRes->peerId;
    const PublicKey selfPubKey = identRes->publicKey;

    spdlog::info("Node identity initialized: PeerId = {}", selfId.toHex());

    // ── Crypto ────────────────────────────────────────────────────────────────
    auto keyExchange   = std::make_shared<SodiumKeyExchange>();
    auto keyDerivation = std::make_shared<SodiumKeyDerivation>();
    auto cryptoProvider = std::make_shared<SodiumCryptoProvider>();
    c.handshake        = std::make_shared<SodiumHandshake>(c.signer, keyExchange, keyDerivation, cryptoProvider);

    // ── Transport Factory ─────────────────────────────────────────────────────
    boost::asio::io_context ioCtx;
    c.transportFactory = std::make_shared<TransportFactory>(ioCtx);

    // ── ICE (stub for now) ────────────────────────────────────────────────────
    auto evictionPolicy   = std::make_shared<LruEvictionPolicy>();
    auto connFactory      = std::make_shared<ConnectionFactory>(nullptr, c.transportFactory, c.handshake);
    auto reconnectPolicy  = std::make_shared<ExponentialBackoffPolicy>();
    c.connectionManager   = std::make_shared<ConnectionManager>(
        connFactory, c.transportFactory, reconnectPolicy, config_.maxConnections
    );

    // ── Message Handler Registry ──────────────────────────────────────────────
    c.handlerRegistry = std::make_shared<MessageHandlerRegistry>(c.executor);
    c.connectionManager->setListener(c.handlerRegistry);

    // ── Delivery Pipeline ─────────────────────────────────────────────────────
    auto directStrategy = std::make_shared<DirectDeliveryStrategy>(c.connectionManager);
    auto relayStrategy  = std::make_shared<RelayDeliveryStrategy>(c.connectionManager);
    auto tracker        = std::make_shared<DeliveryTracker>();
    auto router         = std::make_shared<DeliveryRouter>(
        c.connectionManager, directStrategy, relayStrategy, c.offlineStore
    );
    auto deliveryManager = std::make_shared<DeliveryManager>(tracker, router, c.eventBus);

    // ── Messaging Service ─────────────────────────────────────────────────────
    c.messagingService = std::make_shared<MessagingService>(
        selfId, c.messageRepo, c.conversationRepo, deliveryManager, c.eventBus
    );

    // ── Protocol Handlers ─────────────────────────────────────────────────────
    c.handlerRegistry->registerHandler(MessageType::CHAT, std::make_shared<ChatMessageHandler>(c.messagingService));
    c.handlerRegistry->registerHandler(MessageType::ACK,  std::make_shared<AckMessageHandler>(deliveryManager));
    c.handlerRegistry->registerHandler(MessageType::TYPING, std::make_shared<TypingMessageHandler>(c.messagingService));
    c.handlerRegistry->registerHandler(MessageType::PING, std::make_shared<SystemMessageHandler>(c.connectionManager));
    c.handlerRegistry->registerHandler(MessageType::PONG, std::make_shared<SystemMessageHandler>(c.connectionManager));

    // ── Group Service ─────────────────────────────────────────────────────────
    auto groupKeyManager = std::make_shared<GroupKeyManager>(c.groupKeyRepo);
    c.groupService = std::make_shared<GroupService>(
        selfId, c.groupRepo, groupKeyManager, deliveryManager, c.messagingService, c.eventBus
    );
    c.handlerRegistry->registerHandler(MessageType::GROUP, std::make_shared<GroupMessageHandler>(c.groupService, c.eventBus));

    // ── File Transfer Service ─────────────────────────────────────────────────
    auto localStorage  = std::make_shared<LocalFileStorage>(config_.storageRoot);
    auto chunker       = std::make_shared<FixedSizeChunker>(64 * 1024);
    auto transferMgr   = std::make_shared<TransferManager>(
        localStorage, localStorage, chunker, c.connectionManager, c.fileTransferRepo, c.executor
    );
    c.fileService = std::make_shared<FileService>(transferMgr, localStorage, chunker, c.eventBus);
    auto fileMsgHandler = std::make_shared<FileMessageHandler>(transferMgr);
    auto fileAckHandler = std::make_shared<FileAckMessageHandler>(transferMgr);
    c.handlerRegistry->registerHandler(MessageType::FILE_OFFER,     fileMsgHandler);
    c.handlerRegistry->registerHandler(MessageType::FILE_CHUNK,     fileMsgHandler);
    c.handlerRegistry->registerHandler(MessageType::FILE_CHUNK_ACK, fileAckHandler);

    // ── DHT / Kademlia ────────────────────────────────────────────────────────
    auto routingTable    = std::make_shared<RoutingTable>(selfId, evictionPolicy);
    auto quotaManager    = std::make_shared<StorageQuotaManager>();
    auto dhtStorage      = std::make_shared<DHTStorage>(c.dbPool, quotaManager);
    auto udpSocket       = std::make_shared<GlobalUdpSocket>(ioCtx);
    auto kademliaProto   = std::make_shared<KademliaProtocol>(
        selfId, selfPubKey, c.signer, routingTable, dhtStorage, udpSocket
    );
    auto lookupService   = std::make_shared<LookupService>(routingTable);
    c.kademliaService    = std::make_shared<KademliaService>(
        selfId, routingTable, dhtStorage, lookupService, kademliaProto, c.peerRepo
    );

    // ── Peer Manager ──────────────────────────────────────────────────────────
    c.peerManager = std::make_shared<PeerManager>(c.peerRepo, c.kademliaService, c.eventBus);

    spdlog::info("NodeBuilder: all components assembled successfully");
    return c;
}

}  // namespace p2p
