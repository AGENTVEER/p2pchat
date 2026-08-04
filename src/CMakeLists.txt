# ============================================================
# src/CMakeLists.txt
# Core library and main target definition
# ============================================================

set(P2P_SOURCES
    common/types.cpp
    common/logger.cpp
    common/config.cpp
    common/thread_pool.cpp
    crypto/crypto_manager.cpp
    network/io_context_pool.cpp
    transport/connection.cpp
    transport/connection_manager.cpp
    dht/kbucket.cpp
    dht/routing_table.cpp
    dht/dht_node.cpp
    nat/stun_client.cpp
    nat/nat_traversal.cpp
    storage/database.cpp
    chat/message_router.cpp
    chat/group_manager.cpp
    chat/file_transfer.cpp
    chat/p2p_node.cpp
)

add_library(p2p_core STATIC ${P2P_SOURCES})

target_include_directories(p2p_core PUBLIC
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_BINARY_DIR}
)

target_link_libraries(p2p_core PUBLIC
    p2p_proto
    Boost::system
    Boost::filesystem
    Boost::thread
    Boost::program_options
    OpenSSL::Crypto
    OpenSSL::SSL
    sodium_interface
    spdlog::spdlog
    fmt::fmt
    nlohmann_json::nlohmann_json
    sqlite3_lib
    ZLIB::ZLIB
)

p2p_set_compiler_flags(p2p_core)

# Executable
add_executable(p2p_chat_app main.cpp)
target_link_libraries(p2p_chat_app PRIVATE p2p_core)
p2p_set_compiler_flags(p2p_chat_app)
