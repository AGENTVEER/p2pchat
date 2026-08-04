cmake_minimum_required(VERSION 3.26)

project(p2p_chat
    VERSION 1.0.0
    DESCRIPTION "Distributed Peer-to-Peer Chat Application"
    LANGUAGES C CXX
)

# ============================================================
# C++ Standard
# ============================================================
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================
# Build type default
# ============================================================
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ============================================================
# Options
# ============================================================
option(P2P_BUILD_TESTS     "Build unit and integration tests" ON)
option(P2P_BUILD_BOOTSTRAP "Build the bootstrap node binary"  ON)
option(P2P_ENABLE_ASAN     "Enable AddressSanitizer"          OFF)
option(P2P_ENABLE_TSAN     "Enable ThreadSanitizer"           OFF)

# ============================================================
# CMake modules
# ============================================================
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

include(cmake/CompilerFlags.cmake)
include(cmake/Dependencies.cmake)

# ============================================================
# Protobuf code generation
# ============================================================
include(cmake/Protobuf.cmake)

# ============================================================
# Core library (everything except main)
# ============================================================
add_subdirectory(src)

# ============================================================
# Tests
# ============================================================
if(P2P_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ============================================================
# Bootstrap node
# ============================================================
if(P2P_BUILD_BOOTSTRAP)
    add_subdirectory(bootstrap)
endif()

# ============================================================
# Print summary
# ============================================================
message(STATUS "=== P2P Chat Build Configuration ===")
message(STATUS "  Version      : ${PROJECT_VERSION}")
message(STATUS "  Build type   : ${CMAKE_BUILD_TYPE}")
message(STATUS "  C++ standard : ${CMAKE_CXX_STANDARD}")
message(STATUS "  Tests        : ${P2P_BUILD_TESTS}")
message(STATUS "  Bootstrap    : ${P2P_BUILD_BOOTSTRAP}")
message(STATUS "  ASan         : ${P2P_ENABLE_ASAN}")
message(STATUS "  TSan         : ${P2P_ENABLE_TSAN}")
message(STATUS "=====================================")
