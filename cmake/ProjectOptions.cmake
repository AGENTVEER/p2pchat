include(CMakeDependentOption)

macro(p2p_setup_project_options)
    option(P2P_BUILD_TESTS "Build P2P Chat test suite" ON)
    option(P2P_BUILD_APPS "Build P2P Chat application binaries" ON)
    option(P2P_ENABLE_ASAN "Enable Address Sanitizer" OFF)
    option(P2P_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
endmacro()
