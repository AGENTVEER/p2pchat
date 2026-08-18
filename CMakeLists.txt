cmake_minimum_required(VERSION 3.25)

project(p2p_chat
    VERSION 1.0.0
    DESCRIPTION "High-Performance Modular P2P Encrypted Chat in C++23"
    LANGUAGES CXX C
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include(ProjectOptions)
include(CompilerWarnings)
include(Sanitizers)
include(Dependencies)
include(GenerateProtobuf)

p2p_setup_project_options()

# Generate Protobuf sources
p2p_generate_protobufs(PROTO_HEADERS PROTO_SOURCES)

# Target: p2p_proto
add_library(p2p_proto STATIC ${PROTO_SOURCES} ${PROTO_HEADERS})
target_include_directories(p2p_proto PUBLIC
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
)
target_link_libraries(p2p_proto PUBLIC
    protobuf::libprotobuf
)
p2p_set_compiler_warnings(p2p_proto)

# Target: p2p_core (Core Domain, Application, Security, Persistence, Networking)
file(GLOB_RECURSE P2P_CORE_HEADERS "include/p2p/*.hpp")
file(GLOB_RECURSE P2P_CORE_SOURCES "src/p2p/*.cpp")

add_library(p2p_core STATIC
    ${P2P_CORE_SOURCES}
    ${P2P_CORE_HEADERS}
)

target_include_directories(p2p_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_link_libraries(p2p_core PUBLIC
    p2p_proto
    Boost::system
    unofficial::sodium::sodium
    unofficial::sqlite3::sqlite3
    spdlog::spdlog
)

p2p_set_compiler_warnings(p2p_core)
p2p_enable_sanitizers(p2p_core)

# Target: Application Executable
if(P2P_BUILD_APPS)
    add_executable(p2p_node apps/p2p-node/main.cpp)
    target_link_libraries(p2p_node PRIVATE p2p_core)
    p2p_set_compiler_warnings(p2p_node)
    p2p_enable_sanitizers(p2p_node)
endif()

# Target: Unit & Integration Tests
if(P2P_BUILD_TESTS)
    enable_testing()
    file(GLOB_RECURSE TEST_SOURCES "tests/*.cpp")
    add_executable(p2p_tests ${TEST_SOURCES})
    target_link_libraries(p2p_tests PRIVATE
        p2p_core
        GTest::gtest
        GTest::gtest_main
    )
    p2p_set_compiler_warnings(p2p_tests)
    p2p_enable_sanitizers(p2p_tests)
    
    include(GoogleTest)
    gtest_discover_tests(p2p_tests)
endif()
