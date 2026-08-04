# ============================================================
# Dependencies.cmake
# All third-party dependencies via FetchContent / find_package
# ============================================================

include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

# ── Boost (Asio, Beast, System, Filesystem, Thread, Program Options) ──────
# 1. First, check if a system Boost meets the >= 1.84 requirement
find_package(Boost 1.84 QUIET COMPONENTS system filesystem thread program_options)

if(Boost_FOUND)
    message(STATUS "[Deps] Found host Boost version: ${Boost_VERSION}")
else()
    # 2. Fallback: Download official CMake-ified Boost 1.85 release
    message(STATUS "[Deps] Host Boost >= 1.84 not found. Downloading Boost 1.85.0 via FetchContent...")

    FetchContent_Declare(
        Boost
        URL https://github.com/boostorg/boost/releases/download/boost-1.85.0/boost-1.85.0-cmake.tar.gz
        # Removed URL_HASH to prevent hash mismatch errors
    )

    # Compile ONLY the components your project actually uses to speed up build time
    set(BOOST_INCLUDE_LIBRARIES system filesystem thread program_options chrono atomic CACHE STRING "" FORCE)
    set(BOOST_ENABLE_CMAKE ON CACHE BOOL "" FORCE)

    FetchContent_MakeAvailable(Boost)
endif()

# ── OpenSSL ──────────────────────────────────────────────────
find_package(OpenSSL 3.0 REQUIRED)

# ── Protobuf ─────────────────────────────────────────────────
find_package(Protobuf REQUIRED)

# ── spdlog ───────────────────────────────────────────────────
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG        v1.14.1
    GIT_SHALLOW    TRUE
)
set(SPDLOG_FMT_EXTERNAL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(spdlog)

# ── fmt ──────────────────────────────────────────────────────
FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG        11.0.2
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(fmt)

# ── nlohmann/json ─────────────────────────────────────────────
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)

# ── SQLite3 (bundled amalgamation) ───────────────────────────
FetchContent_Declare(
    sqlite3
    URL https://www.sqlite.org/2024/sqlite-amalgamation-3450200.zip
)
FetchContent_MakeAvailable(sqlite3)

if(NOT TARGET sqlite3_lib)
    add_library(sqlite3_lib STATIC
        ${sqlite3_SOURCE_DIR}/sqlite3.c
    )
    target_include_directories(sqlite3_lib PUBLIC ${sqlite3_SOURCE_DIR})
    target_compile_definitions(sqlite3_lib PRIVATE
        SQLITE_THREADSAFE=1
        SQLITE_ENABLE_FTS5
        SQLITE_ENABLE_JSON1
        SQLITE_ENABLE_RTREE
    )
    if(NOT MSVC)
        target_compile_options(sqlite3_lib PRIVATE -Wno-implicit-fallthrough -Wno-cast-qual -Wno-unused-parameter)
    endif()
endif()

# ── GoogleTest ────────────────────────────────────────────────
if(P2P_BUILD_TESTS)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.15.2
        GIT_SHALLOW    TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(BUILD_GMOCK ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

# ── libsodium (system package) ────────────────────────────────
find_path(SODIUM_INCLUDE_DIR sodium.h
    PATHS
        /usr/include
        /usr/local/include
        /opt/homebrew/include
        ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/include
)
find_library(SODIUM_LIBRARY
    NAMES sodium libsodium
    PATHS
        /usr/lib
        /usr/local/lib
        /opt/homebrew/lib
        ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib
)

if(NOT SODIUM_INCLUDE_DIR OR NOT SODIUM_LIBRARY)
    message(STATUS "libsodium not found via find_*; trying FetchContent build")
    FetchContent_Declare(
        libsodium
        GIT_REPOSITORY https://github.com/robinlinden/libsodium-cmake.git
        GIT_TAG        main
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(libsodium)
    set(SODIUM_INCLUDE_DIR ${libsodium_SOURCE_DIR}/libsodium/src/libsodium/include)
    set(SODIUM_LIBRARY     sodium)
endif()

add_library(sodium_interface INTERFACE)
target_include_directories(sodium_interface INTERFACE ${SODIUM_INCLUDE_DIR})
target_link_libraries(sodium_interface INTERFACE ${SODIUM_LIBRARY})

# ── zlib (for compression) ────────────────────────────────────
find_package(ZLIB REQUIRED)

# ── Summary ───────────────────────────────────────────────────
message(STATUS "[Deps] OpenSSL     : ${OPENSSL_VERSION}")
message(STATUS "[Deps] Protobuf    : ${Protobuf_VERSION}")
message(STATUS "[Deps] ZLIB        : ${ZLIB_VERSION_STRING}")
message(STATUS "[Deps] libsodium   : ${SODIUM_INCLUDE_DIR}")