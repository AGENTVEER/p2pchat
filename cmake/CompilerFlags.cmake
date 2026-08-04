# ============================================================
# CompilerFlags.cmake
# Unified compiler flag management for all targets
# ============================================================

# Common warnings
set(P2P_COMMON_WARNINGS
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wconversion
    -Wsign-conversion
    -Wnull-dereference
    -Wdouble-promotion
    -Wformat=2
    -Wno-unused-parameter
)

# MSVC equivalents
set(P2P_MSVC_WARNINGS
    /W4
    /WX
    /permissive-
    /w14640   # thread-unsafe static member initialization
    /w14826   # conversion from 'type1' to 'type2' is sign-extended
    /w14905   # wide string literal cast to 'LPSTR'
    /w14906   # string literal cast to 'LPWSTR'
    /w14928   # illegal copy-initialization
    /wd4100   # unreferenced formal parameter (equivalent of -Wno-unused-parameter)
)

function(p2p_set_compiler_flags target)
    if(MSVC)
        target_compile_options(${target} PRIVATE ${P2P_MSVC_WARNINGS})
        target_compile_definitions(${target} PRIVATE
            _WIN32_WINNT=0x0A00   # Windows 10
            WIN32_LEAN_AND_MEAN
            NOMINMAX
            _CRT_SECURE_NO_WARNINGS
        )
    else()
        target_compile_options(${target} PRIVATE ${P2P_COMMON_WARNINGS})
    endif()

    # Sanitizers
    if(P2P_ENABLE_ASAN AND NOT MSVC)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()

    if(P2P_ENABLE_TSAN AND NOT MSVC)
        target_compile_options(${target} PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=thread)
    endif()

    # Release optimizations
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        if(MSVC)
            target_compile_options(${target} PRIVATE /O2 /GL /DNDEBUG)
        else()
            target_compile_options(${target} PRIVATE -O3 -march=native -DNDEBUG)
        endif()
    endif()
endfunction()
