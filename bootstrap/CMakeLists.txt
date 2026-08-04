# ============================================================
# bootstrap/CMakeLists.txt
# ============================================================

add_executable(p2p_bootstrap main.cpp)
target_link_libraries(p2p_bootstrap PRIVATE p2p_core)
p2p_set_compiler_flags(p2p_bootstrap)
