#pragma once

// src/p2p/composition/NodeBuilder.hpp

#include "p2p/application/dht/KademliaService.hpp"
#include "p2p/application/events/EventBus.hpp"
#include "p2p/application/events/TaskExecutor.hpp"
#include "p2p/application/file_transfer/FileService.hpp"
#include "p2p/application/file_transfer/FixedSizeChunker.hpp"
#include "p2p/application/group/GroupService.hpp"
#include "p2p/application/identity/IdentityService.hpp"
#include "p2p/application/identity/ProfileService.hpp"
#include "p2p/application/messaging/MessagingService.hpp"
#include "p2p/application/peer/PeerManager.hpp"
#include "p2p/infrastructure/crypto/SodiumHandshake.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyDerivation.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyExchange.hpp"
#include "p2p/infrastructure/crypto/SodiumSigner.hpp"
#include "p2p/infrastructure/filesystem/LocalFileStorage.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionManager.hpp"
#include "p2p/infrastructure/networking/ice/ICEAgent.hpp"
#include "p2p/infrastructure/networking/TransportFactory.hpp"
#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/infrastructure/persistence/SqliteIdentityRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteProfileRepository.hpp"
#include "p2p/infrastructure/persistence/SqlitePeerRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteMessageRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteConversationRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteGroupRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteGroupKeyRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteFileTransferRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteOfflineMessageStore.hpp"
#include "p2p/infrastructure/protocol/handlers/MessageHandlerRegistry.hpp"
#include "p2p/infrastructure/protocol/handlers/ChatMessageHandler.hpp"
#include "p2p/infrastructure/protocol/handlers/AckMessageHandler.hpp"
#include "p2p/infrastructure/protocol/handlers/TypingMessageHandler.hpp"
#include "p2p/infrastructure/protocol/handlers/SystemMessageHandler.hpp"
#include "p2p/infrastructure/protocol/handlers/GroupMessageHandler.hpp"
#include "p2p/infrastructure/protocol/handlers/FileMessageHandler.hpp"

#include <memory>
#include <string>

namespace p2p {

struct NodeConfig {
    std::string dbPath        = "p2p_chat.db";
    std::string storageRoot   = "./files";
    std::uint16_t listenPort  = 7777;
    std::uint32_t threadCount = 4;
    std::uint32_t maxConnections = 500;

    // ICE / STUN / TURN
    std::string stunServer;
    std::string turnServer;
    std::string turnUsername;
    std::string turnPassword;
};

/// All assembled subsystems, held as shared_ptrs to be injected into NodeRuntime.
struct NodeComponents {
    // Infra
    std::shared_ptr<DatabaseConnectionPool>  dbPool;
    std::shared_ptr<TaskExecutor>            executor;
    std::shared_ptr<EventBus>               eventBus;
    std::shared_ptr<TransportFactory>        transportFactory;
    std::shared_ptr<MessageHandlerRegistry>  handlerRegistry;

    // Crypto
    std::shared_ptr<SodiumSigner>            signer;
    std::shared_ptr<SodiumHandshake>         handshake;

    // Persistence
    std::shared_ptr<SqliteIdentityRepository>     identityRepo;
    std::shared_ptr<SqliteProfileRepository>      profileRepo;
    std::shared_ptr<SqlitePeerRepository>         peerRepo;
    std::shared_ptr<SqliteMessageRepository>      messageRepo;
    std::shared_ptr<SqliteConversationRepository> conversationRepo;
    std::shared_ptr<SqliteGroupRepository>        groupRepo;
    std::shared_ptr<SqliteGroupKeyRepository>     groupKeyRepo;
    std::shared_ptr<SqliteFileTransferRepository> fileTransferRepo;
    std::shared_ptr<SqliteOfflineMessageStore>    offlineStore;

    // Connection layer
    std::shared_ptr<ConnectionManager>       connectionManager;

    // Application services
    std::shared_ptr<IdentityService>         identityService;
    std::shared_ptr<ProfileService>          profileService;
    std::shared_ptr<PeerManager>             peerManager;
    std::shared_ptr<MessagingService>        messagingService;
    std::shared_ptr<GroupService>            groupService;
    std::shared_ptr<FileService>             fileService;
    std::shared_ptr<KademliaService>         kademliaService;
};

class NodeBuilder {
public:
    NodeBuilder& withConfig(NodeConfig config) noexcept;

    [[nodiscard]] Result<NodeComponents> build();

private:
    NodeConfig config_;
};

}  // namespace p2p
