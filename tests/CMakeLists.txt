# ============================================================
# tests/CMakeLists.txt
# Unit and integration test targets
# ============================================================

add_executable(unit_tests
    unit/test_dht.cpp
    unit/test_crypto.cpp
)
target_link_libraries(unit_tests PRIVATE p2p_core gtest_main gmock)
p2p_set_compiler_flags(unit_tests)

add_executable(integration_tests
    integration/test_multi_peer.cpp
)
target_link_libraries(integration_tests PRIVATE p2p_core gtest_main gmock)
p2p_set_compiler_flags(integration_tests)

include(GoogleTest)
gtest_discover_tests(unit_tests)
gtest_discover_tests(integration_tests)
