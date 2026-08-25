# cmake/ProjectOptions.cmake
# Aggregates project-wide options and applies them to a target.

include(CMakeDependentOption)
include(${CMAKE_CURRENT_LIST_DIR}/CompilerWarnings.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/Sanitizers.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/StaticAnalysis.cmake)

option(P2P_ENABLE_WARNINGS    "Enable strict compiler warnings"        ON)
option(P2P_WARNINGS_AS_ERRORS "Treat compiler warnings as errors"      OFF)
option(P2P_BUILD_TESTS        "Build unit and integration tests"        ON)
option(P2P_BUILD_BENCHMARKS   "Build performance benchmarks"           OFF)
option(P2P_BUILD_FUZZ_TARGETS "Build fuzz targets (requires libFuzzer)" OFF)

option(ENABLE_SANITIZER_ADDRESS          "Enable AddressSanitizer"          OFF)
option(ENABLE_SANITIZER_UNDEFINED_BEHAVIOR "Enable UndefinedBehaviorSanitizer" OFF)
option(ENABLE_SANITIZER_THREAD           "Enable ThreadSanitizer"           OFF)
option(ENABLE_SANITIZER_LEAK             "Enable LeakSanitizer"             OFF)

# Interface target that propagates all project-wide compile options
add_library(p2p_project_options INTERFACE)

function(apply_project_options target_name)
    if(P2P_ENABLE_WARNINGS)
        set_project_warnings(${target_name})
    endif()
    enable_sanitizers(${target_name})
endfunction()
