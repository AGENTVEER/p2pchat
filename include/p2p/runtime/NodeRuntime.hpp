#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/logging/Logger.hpp"
#include "p2p/runtime/TaskExecutor.hpp"
#include "p2p/events/EventBus.hpp"
#include "p2p/persistence/database/DatabaseConnectionPool.hpp"
#include "p2p/persistence/sqlite/SqliteRepositories.hpp"
#include "p2p/security/SodiumCrypto.hpp"
#include "p2p/networking/transport/AsioTransports.hpp"
#include "p2p/networking/handshake/Handshake.hpp"
#include "p2p/networking/connection/ConnectionManager.hpp"
#include "p2p/networking/protocol/MessageHandlerRegistry.hpp"
#include "p2p/discovery/kademlia/Kademlia.hpp"
#include "p2p/application/services/Services.hpp"
#include "p2p/application/file_transfer/FileTransfer.hpp"
#include <string>
#include <vector>
#include <memory>

namespace p2p::runtime {

struct Config {
    std::string bootstrapAddress{"127.0.0.1"};
    uint16_t bootstrapPort{4000};
    std::string stunAddress{"stun.l.google.com"};
    uint16_t stunPort{19302};
    std::string turnAddress{""};
    uint16_t turnPort{3478};
    std::string databasePath{"p2p_node.db"};
    std::vector<uint16_t> listenPorts{4000};
    uint32_t maxConnections{100};

    [[nodiscard]] common::Result<void> validate() const {
        if (databasePath.empty()) {
            return common::Error(common::ErrorCode::InvalidArguments, "databasePath cannot be empty");
        }
        if (listenPorts.empty()) {
            return common::Error(common::ErrorCode::InvalidArguments, "At least one listenPort must be specified");
        }
        return common::Result<void>::ok();
    }
};

class NodeRuntime {
public:
    explicit NodeRuntime(Config config) : config_(std::move(config)) {}

    ~NodeRuntime() {
        stop();
    }

    common::Result<void> start() {
        LOG_INFO("Starting P2P NodeRuntime...");
        auto valRes = config_.validate();
        if (!valRes.isOk()) return valRes.error();

        // 1. TaskExecutor & EventBus
        taskExecutor_ = std::make_shared<TaskExecutor>(4);
        eventBus_ = std::make_shared<events::EventBus>(taskExecutor_);

        // 2. Database & Repositories
        dbPool_ = persistence::DatabaseConnectionPool::create(config_.databasePath, 4);
        dbPool_->applySchema();

        identityRepo_ = std::make_shared<persistence::SqliteIdentityRepository>(dbPool_);
        profileRepo_ = std::make_shared<persistence::SqliteProfileRepository>(dbPool_);
        peerRepo_ = std::make_shared<persistence::SqlitePeerRepository>(dbPool_);
        messageRepo_ = std::make_shared<persistence::SqliteMessageRepository>(dbPool_);
        conversationRepo_ = std::make_shared<persistence::SqliteConversationRepository>(dbPool_);
        groupRepo_ = std::make_shared<persistence::SqliteGroupRepository>(dbPool_);
        groupKeyRepo_ = std::make_shared<persistence::SqliteGroupKeyRepository>(dbPool_);
        fileRepo_ = std::make_shared<persistence::SqliteFileTransferRepository>(dbPool_);
        offlineStore_ = std::make_shared<persistence::SqliteOfflineMessageStore>(dbPool_);

        // 3. Identity & Profile
        identityService_ = std::make_shared<application::IdentityService>(identityRepo_);
        identityService_->loadOrCreate();
        profileService_ = std::make_shared<application::ProfileService>(profileRepo_);
        profileService_->loadOrCreate();

        auto selfIdentity = identityService_->getIdentity();
        LOG_INFO("Node Identity loaded. PeerId: {}", selfIdentity.peerId.toHex());

        // 4. Crypto & Transport
        auto keyExchange = std::make_shared<security::X25519KeyExchange>();
        auto keyDerivation = std::make_shared<security::HkdfKeyDerivation>();
        auto cryptoProvider = std::make_shared<security::SodiumAeadCryptoProvider>();
        auto frameCodec = std::make_shared<networking::BinaryFrameCodec>();

        transportFactory_ = std::make_shared<networking::AsioTransportFactory>(taskExecutor_->ioContext());
        auto handshake = std::make_shared<networking::Handshake>(identityService_, keyExchange, keyDerivation, cryptoProvider);
        iceAgent_ = std::make_shared<networking::ICEAgent>(transportFactory_);

        auto connFactory = std::make_shared<networking::ConnectionFactory>(iceAgent_, transportFactory_, handshake, frameCodec);
        connectionPool_ = std::make_shared<networking::ConnectionPool>(config_.maxConnections);
        connectionManager_ = std::make_shared<networking::ConnectionManager>(connectionPool_, connFactory, transportFactory_);

        // 5. DHT
        dhtSocket_ = std::make_shared<networking::AsioUdpDatagramSocket>(taskExecutor_->ioContext());
        dhtSocket_->bind(config_.listenPorts.front());

        auto routingTable = std::make_shared<discovery::RoutingTable>(selfIdentity.peerId);
        auto quotaManager = std::make_shared<discovery::StorageQuotaManager>();
        auto dhtStorage = std::make_shared<discovery::DHTStorage>(identityService_, quotaManager);
        auto dhtProtocol = std::make_shared<discovery::KademliaProtocol>(dhtSocket_, identityService_, routingTable, dhtStorage);
        dhtSocket_->setDatagramListener(dhtProtocol);

        kademliaService_ = std::make_shared<discovery::KademliaService>(routingTable, dhtStorage, dhtProtocol);
        peerManager_ = std::make_shared<application::PeerManager>(peerRepo_, kademliaService_, connectionManager_);

        // 6. Delivery & Messaging
        auto directStrategy = std::make_shared<application::DirectDeliveryStrategy>(connectionManager_);
        auto relayStrategy = std::make_shared<application::RelayDeliveryStrategy>(connectionManager_);
        auto deliveryRouter = std::make_shared<application::DeliveryRouter>(connectionManager_, directStrategy, relayStrategy, offlineStore_);
        auto deliveryTracker = std::make_shared<application::DeliveryTracker>();
        deliveryManager_ = std::make_shared<application::DeliveryManager>(deliveryTracker, deliveryRouter);

        messagingService_ = std::make_shared<application::MessagingService>(
            messageRepo_, conversationRepo_, deliveryManager_, eventBus_, selfIdentity.peerId);

        auto groupKeyManager = std::make_shared<application::GroupKeyManager>(groupKeyRepo_);
        groupService_ = std::make_shared<application::GroupService>(
            groupRepo_, groupKeyManager, deliveryManager_, messagingService_, eventBus_, selfIdentity.peerId);

        // 7. File Transfer
        fileStorage_ = std::make_shared<application::LocalFileStorage>();
        chunker_ = std::make_shared<application::FixedSizeChunker>(64 * 1024);
        transferManager_ = std::make_shared<application::TransferManager>(
            fileStorage_, fileStorage_, chunker_, connectionManager_, fileRepo_, taskExecutor_);
        fileService_ = std::make_shared<application::FileService>(transferManager_, fileStorage_, chunker_);

        // 8. Protocol message registry & listeners
        messageHandlerRegistry_ = std::make_shared<networking::MessageHandlerRegistry>(taskExecutor_);
        messageHandlerRegistry_->registerHandler(common::MessageType::Chat, std::make_shared<networking::ChatMessageHandler>(messagingService_));
        messageHandlerRegistry_->registerHandler(common::MessageType::Ack, std::make_shared<networking::AckMessageHandler>(deliveryManager_));
        messageHandlerRegistry_->registerHandler(common::MessageType::FileOffer, std::make_shared<networking::FileMessageHandler>(transferManager_));
        messageHandlerRegistry_->registerHandler(common::MessageType::FileChunk, std::make_shared<networking::FileMessageHandler>(transferManager_));
        messageHandlerRegistry_->registerHandler(common::MessageType::Ping, std::make_shared<networking::SystemMessageHandler>(connectionManager_));

        connectionManager_->setListener(messageHandlerRegistry_);

        // Start listening
        auto listenRes = connectionManager_->startListening(config_.listenPorts);
        if (!listenRes.isOk()) return listenRes.error();

        LOG_INFO("P2P NodeRuntime started successfully on port {}", config_.listenPorts.front());
        return common::Result<void>::ok();
    }

    common::Result<void> stop() {
        if (connectionManager_) {
            connectionManager_->shutdown();
        }
        if (dhtSocket_) {
            dhtSocket_->close();
        }
        if (taskExecutor_) {
            taskExecutor_->shutdown();
        }
        LOG_INFO("P2P NodeRuntime stopped.");
        return common::Result<void>::ok();
    }

    // Public Service Accessors
    [[nodiscard]] std::shared_ptr<application::IdentityService> identityService() const noexcept { return identityService_; }
    [[nodiscard]] std::shared_ptr<application::ProfileService> profileService() const noexcept { return profileService_; }
    [[nodiscard]] std::shared_ptr<application::PeerManager> peerManager() const noexcept { return peerManager_; }
    [[nodiscard]] std::shared_ptr<application::MessagingService> messagingService() const noexcept { return messagingService_; }
    [[nodiscard]] std::shared_ptr<application::GroupService> groupService() const noexcept { return groupService_; }
    [[nodiscard]] std::shared_ptr<application::FileService> fileService() const noexcept { return fileService_; }
    [[nodiscard]] std::shared_ptr<events::EventBus> eventBus() const noexcept { return eventBus_; }

private:
    Config config_;

    std::shared_ptr<runtime::TaskExecutor> taskExecutor_;
    std::shared_ptr<events::EventBus> eventBus_;
    std::shared_ptr<persistence::DatabaseConnectionPool> dbPool_;

    std::shared_ptr<persistence::IIdentityRepository> identityRepo_;
    std::shared_ptr<persistence::IProfileRepository> profileRepo_;
    std::shared_ptr<persistence::IPeerRepository> peerRepo_;
    std::shared_ptr<persistence::IMessageRepository> messageRepo_;
    std::shared_ptr<persistence::IConversationRepository> conversationRepo_;
    std::shared_ptr<persistence::IGroupRepository> groupRepo_;
    std::shared_ptr<persistence::IGroupKeyRepository> groupKeyRepo_;
    std::shared_ptr<persistence::IFileTransferRepository> fileRepo_;
    std::shared_ptr<persistence::IOfflineMessageStore> offlineStore_;

    std::shared_ptr<application::IdentityService> identityService_;
    std::shared_ptr<application::ProfileService> profileService_;
    std::shared_ptr<networking::ITransportFactory> transportFactory_;
    std::shared_ptr<networking::IICEAgent> iceAgent_;
    std::shared_ptr<networking::ConnectionPool> connectionPool_;
    std::shared_ptr<networking::ConnectionManager> connectionManager_;
    std::shared_ptr<networking::MessageHandlerRegistry> messageHandlerRegistry_;

    std::shared_ptr<networking::IDatagramSocket> dhtSocket_;
    std::shared_ptr<discovery::KademliaService> kademliaService_;
    std::shared_ptr<application::PeerManager> peerManager_;

    std::shared_ptr<application::IDeliveryManager> deliveryManager_;
    std::shared_ptr<application::MessagingService> messagingService_;
    std::shared_ptr<application::GroupService> groupService_;

    std::shared_ptr<application::LocalFileStorage> fileStorage_;
    std::shared_ptr<application::IChunker> chunker_;
    std::shared_ptr<application::TransferManager> transferManager_;
    std::shared_ptr<application::FileService> fileService_;
};

} // namespace p2p::runtime
