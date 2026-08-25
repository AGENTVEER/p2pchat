cmake_minimum_required(VERSION 3.25)

project(
    p2p_chat
    VERSION 0.1.0
    DESCRIPTION "Production-quality C++23 P2P chat application"
    LANGUAGES CXX
)

# ─── C++ Standard ────────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ─── CMake Modules ───────────────────────────────────────────────────────────
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(ProjectOptions)
include(Dependencies)
include(GNUInstallDirs)

# ─── Position Independent Code ───────────────────────────────────────────────
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ─── Export Compile Commands (for clang-tidy/IDE) ────────────────────────────
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ─── vcpkg toolchain (auto-detected via CMAKE_TOOLCHAIN_FILE preset) ─────────
# Nothing needed here — vcpkg sets itself up via the toolchain file in presets.

# ─── Protobuf code generation helper ─────────────────────────────────────────
set(PROTO_OUTPUT_DIR "${CMAKE_BINARY_DIR}/proto_generated")
file(MAKE_DIRECTORY "${PROTO_OUTPUT_DIR}")

function(p2p_generate_proto)
    cmake_parse_arguments(ARG "" "TARGET" "PROTOS" ${ARGN})
    set(PROTO_SRCS)
    set(PROTO_HDRS)
    foreach(PROTO_FILE ${ARG_PROTOS})
        get_filename_component(PROTO_NAME "${PROTO_FILE}" NAME_WE)
        set(PROTO_SRC "${PROTO_OUTPUT_DIR}/${PROTO_NAME}.pb.cc")
        set(PROTO_HDR "${PROTO_OUTPUT_DIR}/${PROTO_NAME}.pb.h")
        add_custom_command(
            OUTPUT "${PROTO_SRC}" "${PROTO_HDR}"
            COMMAND protobuf::protoc
            ARGS
                --cpp_out="${PROTO_OUTPUT_DIR}"
                -I "${CMAKE_SOURCE_DIR}/proto"
                "${CMAKE_SOURCE_DIR}/proto/${PROTO_FILE}"
            DEPENDS "${CMAKE_SOURCE_DIR}/proto/${PROTO_FILE}"
            COMMENT "Generating protobuf for ${PROTO_FILE}"
            VERBATIM
        )
        list(APPEND PROTO_SRCS "${PROTO_SRC}")
        list(APPEND PROTO_HDRS "${PROTO_HDR}")
    endforeach()
    add_library(${ARG_TARGET} STATIC ${PROTO_SRCS} ${PROTO_HDRS})
    target_link_libraries(${ARG_TARGET} PUBLIC protobuf::libprotobuf)
    target_include_directories(${ARG_TARGET} PUBLIC "${PROTO_OUTPUT_DIR}")
    set_target_properties(${ARG_TARGET} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
    )
endfunction()

# ─── Generated Protobuf Library ───────────────────────────────────────────────
p2p_generate_proto(
    TARGET p2p_proto
    PROTOS
        common.proto
        identity.proto
        messaging.proto
        group.proto
        file_transfer.proto
        handshake.proto
        dht.proto
        protocol.proto
)

# ─── Domain Library ───────────────────────────────────────────────────────────
add_library(p2p_domain
    src/p2p/domain/connection/ConnectionStateMachine.cpp
    src/p2p/domain/file_transfer/FileTransferStateMachine.cpp
    src/p2p/domain/file_transfer/ChunkBitfield.cpp
    src/p2p/domain/delivery/DeliveryRecord.cpp
    src/p2p/domain/security/ReplayWindow.cpp
    src/p2p/domain/security/SendCryptoState.cpp
    src/p2p/domain/security/ReceiveCryptoState.cpp
    src/p2p/domain/security/SecureSession.cpp
)
target_include_directories(p2p_domain PUBLIC
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_features(p2p_domain PUBLIC cxx_std_23)
apply_project_options(p2p_domain)
# Domain must NOT link against infrastructure libraries (enforced here)

# ─── Application Services Library ────────────────────────────────────────────
add_library(p2p_application
    src/p2p/application/events/EventBus.cpp
    src/p2p/application/events/TaskExecutor.cpp
    src/p2p/application/identity/IdentityService.cpp
    src/p2p/application/identity/ProfileService.cpp
    src/p2p/application/peer/PeerManager.cpp
    src/p2p/application/messaging/MessagingService.cpp
    src/p2p/application/delivery/DeliveryManager.cpp
    src/p2p/application/delivery/DeliveryRouter.cpp
    src/p2p/application/delivery/DeliveryTracker.cpp
    src/p2p/application/delivery/DirectDeliveryStrategy.cpp
    src/p2p/application/delivery/RelayDeliveryStrategy.cpp
    src/p2p/application/group/GroupService.cpp
    src/p2p/application/group/GroupKeyManager.cpp
    src/p2p/application/file_transfer/FileService.cpp
    src/p2p/application/file_transfer/TransferManager.cpp
    src/p2p/application/file_transfer/FixedSizeChunker.cpp
    src/p2p/application/file_transfer/AdaptiveChunker.cpp
    src/p2p/application/dht/KademliaService.cpp
    src/p2p/application/dht/RoutingTable.cpp
    src/p2p/application/dht/KBucket.cpp
    src/p2p/application/dht/DHTStorage.cpp
    src/p2p/application/dht/LookupService.cpp
    src/p2p/application/dht/KademliaProtocol.cpp
    src/p2p/application/dht/LruEvictionPolicy.cpp
    src/p2p/application/dht/LeastReliableEvictionPolicy.cpp
    src/p2p/application/dht/StorageQuotaManager.cpp
)
target_link_libraries(p2p_application
    PUBLIC  p2p_domain
    PRIVATE spdlog::spdlog
)
target_compile_features(p2p_application PUBLIC cxx_std_23)
apply_project_options(p2p_application)

# ─── Persistence Library ──────────────────────────────────────────────────────
add_library(p2p_persistence
    src/p2p/infrastructure/persistence/DatabaseConnection.cpp
    src/p2p/infrastructure/persistence/DatabaseConnectionPool.cpp
    src/p2p/infrastructure/persistence/SqliteIdentityRepository.cpp
    src/p2p/infrastructure/persistence/SqliteProfileRepository.cpp
    src/p2p/infrastructure/persistence/SqlitePeerRepository.cpp
    src/p2p/infrastructure/persistence/SqliteMessageRepository.cpp
    src/p2p/infrastructure/persistence/SqliteConversationRepository.cpp
    src/p2p/infrastructure/persistence/SqliteGroupRepository.cpp
    src/p2p/infrastructure/persistence/SqliteGroupKeyRepository.cpp
    src/p2p/infrastructure/persistence/SqliteFileTransferRepository.cpp
    src/p2p/infrastructure/persistence/SqliteOfflineMessageStore.cpp
)
target_link_libraries(p2p_persistence
    PUBLIC  p2p_domain
    PRIVATE SQLite::SQLite3
            nlohmann_json::nlohmann_json
            spdlog::spdlog
)
target_compile_features(p2p_persistence PUBLIC cxx_std_23)
apply_project_options(p2p_persistence)

# ─── Crypto / Security Library ────────────────────────────────────────────────
add_library(p2p_security
    src/p2p/infrastructure/crypto/SodiumSigner.cpp
    src/p2p/infrastructure/crypto/SodiumKeyExchange.cpp
    src/p2p/infrastructure/crypto/SodiumKeyDerivation.cpp
    src/p2p/infrastructure/crypto/SodiumCryptoProvider.cpp
    src/p2p/infrastructure/crypto/SodiumHandshake.cpp
)
target_link_libraries(p2p_security
    PUBLIC  p2p_domain
    PRIVATE unofficial-sodium::sodium
            spdlog::spdlog
)
target_compile_features(p2p_security PUBLIC cxx_std_23)
apply_project_options(p2p_security)

# ─── Protocol / Serialization Library ────────────────────────────────────────
add_library(p2p_protocol
    src/p2p/infrastructure/serialization/BinaryFrameCodec.cpp
    src/p2p/infrastructure/serialization/ProtoConverter.cpp
    src/p2p/infrastructure/protocol/handlers/MessageHandlerRegistry.cpp
    src/p2p/infrastructure/protocol/handlers/ChatMessageHandler.cpp
    src/p2p/infrastructure/protocol/handlers/GroupMessageHandler.cpp
    src/p2p/infrastructure/protocol/handlers/FileMessageHandler.cpp
    src/p2p/infrastructure/protocol/handlers/FileAckMessageHandler.cpp
    src/p2p/infrastructure/protocol/handlers/AckMessageHandler.cpp
    src/p2p/infrastructure/protocol/handlers/TypingMessageHandler.cpp
    src/p2p/infrastructure/protocol/handlers/SystemMessageHandler.cpp
)
target_link_libraries(p2p_protocol
    PUBLIC  p2p_domain p2p_application p2p_proto
    PRIVATE spdlog::spdlog
)
target_compile_features(p2p_protocol PUBLIC cxx_std_23)
apply_project_options(p2p_protocol)

# ─── Network / Transport Library ──────────────────────────────────────────────
add_library(p2p_network
    src/p2p/infrastructure/networking/TcpTransport.cpp
    src/p2p/infrastructure/networking/UdpTransport.cpp
    src/p2p/infrastructure/networking/GlobalUdpSocket.cpp
    src/p2p/infrastructure/networking/TcpServerTransport.cpp
    src/p2p/infrastructure/networking/QuicTransport.cpp
    src/p2p/infrastructure/networking/QuicServerTransport.cpp
    src/p2p/infrastructure/networking/TransportFactory.cpp
    src/p2p/infrastructure/networking/ice/ICEAgent.cpp
    src/p2p/infrastructure/networking/ice/ICEStateMachine.cpp
    src/p2p/infrastructure/networking/ice/CandidateGatherer.cpp
    src/p2p/infrastructure/networking/ice/HostCandidateProvider.cpp
    src/p2p/infrastructure/networking/ice/StunCandidateProvider.cpp
    src/p2p/infrastructure/networking/ice/TurnCandidateProvider.cpp
    src/p2p/infrastructure/networking/ice/CandidatePairController.cpp
    src/p2p/infrastructure/networking/ice/ConnectivityChecker.cpp
    src/p2p/infrastructure/networking/ice/DefaultPrioritizer.cpp
    src/p2p/infrastructure/networking/ice/PreferRelayPrioritizer.cpp
    src/p2p/infrastructure/networking/connection/Connection.cpp
    src/p2p/infrastructure/networking/connection/ConnectionPool.cpp
    src/p2p/infrastructure/networking/connection/ConnectionFactory.cpp
    src/p2p/infrastructure/networking/connection/ConnectionManager.cpp
    src/p2p/infrastructure/networking/connection/ExponentialBackoffPolicy.cpp
    src/p2p/infrastructure/networking/connection/LinearBackoffPolicy.cpp
)
target_link_libraries(p2p_network
    PUBLIC  p2p_domain p2p_security p2p_protocol
            Boost::asio Boost::system
    PRIVATE spdlog::spdlog
)
target_compile_features(p2p_network PUBLIC cxx_std_23)
apply_project_options(p2p_network)

# ─── Filesystem Infrastructure Library ───────────────────────────────────────
add_library(p2p_filesystem
    src/p2p/infrastructure/filesystem/LocalFileStorage.cpp
)
target_link_libraries(p2p_filesystem
    PUBLIC  p2p_domain
    PRIVATE spdlog::spdlog
)
target_compile_features(p2p_filesystem PUBLIC cxx_std_23)
apply_project_options(p2p_filesystem)

# ─── Composition / Node Library ───────────────────────────────────────────────
add_library(p2p_node
    src/p2p/composition/NodeBuilder.cpp
    src/p2p/composition/NodeRuntime.cpp
    src/p2p/api/NodeAPI.cpp
)
target_link_libraries(p2p_node
    PUBLIC
        p2p_domain
        p2p_application
        p2p_persistence
        p2p_security
        p2p_protocol
        p2p_network
        p2p_filesystem
    PRIVATE
        spdlog::spdlog
)
target_compile_features(p2p_node PUBLIC cxx_std_23)
apply_project_options(p2p_node)

# ─── Chat Node Application ────────────────────────────────────────────────────
add_executable(chat_node apps/chat_node/main.cpp)
target_link_libraries(chat_node PRIVATE p2p_node spdlog::spdlog)
target_compile_features(chat_node PRIVATE cxx_std_23)
apply_project_options(chat_node)

# ─── Tests ────────────────────────────────────────────────────────────────────
if(P2P_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ─── Benchmarks ───────────────────────────────────────────────────────────────
if(P2P_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# ─── Install Rules ────────────────────────────────────────────────────────────
install(TARGETS chat_node RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
