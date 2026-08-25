cmake_minimum_required(VERSION 3.25)

# Tests CMakeLists.txt — registered as subdirectory from root CMakeLists

find_package(GTest CONFIG REQUIRED)
enable_testing()

# ── Helper function ────────────────────────────────────────────────────────────
function(add_p2p_test TARGET_NAME)
    cmake_parse_arguments(PT "" "" "SOURCES;DEPS" ${ARGN})
    add_executable(${TARGET_NAME} ${PT_SOURCES})
    target_link_libraries(${TARGET_NAME}
        PRIVATE
            ${PT_DEPS}
            GTest::gtest
            GTest::gtest_main
    )
    target_include_directories(${TARGET_NAME} PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/include
    )
    add_test(NAME ${TARGET_NAME} COMMAND ${TARGET_NAME})
    set_tests_properties(${TARGET_NAME} PROPERTIES TIMEOUT 60)
endfunction()

# ── Unit tests ─────────────────────────────────────────────────────────────────
add_p2p_test(test_value_objects
    SOURCES unit/test_value_objects.cpp
    DEPS    p2p_domain p2p_common
)

add_p2p_test(test_connection_state_machine
    SOURCES unit/test_connection_state_machine.cpp
    DEPS    p2p_domain
)

add_p2p_test(test_replay_window
    SOURCES unit/test_replay_window.cpp
    DEPS    p2p_domain
)

add_p2p_test(test_chunk_bitfield
    SOURCES unit/test_chunk_bitfield.cpp
    DEPS    p2p_domain
)

add_p2p_test(test_task_executor
    SOURCES unit/test_task_executor.cpp
    DEPS    p2p_application
)

add_p2p_test(test_delivery_tracker
    SOURCES unit/test_delivery_tracker.cpp
    DEPS    p2p_application p2p_domain
)

add_p2p_test(test_kbucket
    SOURCES unit/test_kbucket.cpp
    DEPS    p2p_application
)

add_p2p_test(test_routing_table
    SOURCES unit/test_routing_table.cpp
    DEPS    p2p_application
)

# ── Protocol tests ─────────────────────────────────────────────────────────────
add_p2p_test(test_binary_frame_codec
    SOURCES protocol/test_binary_frame_codec.cpp
    DEPS    p2p_protocol p2p_domain
)

# ── Security tests ─────────────────────────────────────────────────────────────
add_p2p_test(test_sodium_crypto
    SOURCES security/test_sodium_crypto.cpp
    DEPS    p2p_security p2p_domain unofficial-sodium::sodium
)

# ── Persistence tests ──────────────────────────────────────────────────────────
add_p2p_test(test_sqlite_repositories
    SOURCES persistence/test_sqlite_repositories.cpp
    DEPS    p2p_persistence p2p_domain SQLite::SQLite3
)
