function(enable_sanitizers target_name)
    if(CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
        # MSVC only supports AddressSanitizer natively
        if(ENABLE_SANITIZER_ADDRESS)
            target_compile_options(${target_name} PRIVATE /fsanitize=address)
        endif()
        return()
    endif()

    set(SANITIZERS "")

    if(ENABLE_SANITIZER_ADDRESS)
        list(APPEND SANITIZERS "address")
    endif()

    if(ENABLE_SANITIZER_UNDEFINED_BEHAVIOR)
        list(APPEND SANITIZERS "undefined")
    endif()

    if(ENABLE_SANITIZER_THREAD)
        if(ENABLE_SANITIZER_ADDRESS OR ENABLE_SANITIZER_UNDEFINED_BEHAVIOR)
            message(WARNING "ThreadSanitizer is not compatible with AddressSanitizer or UBSan. Disabling TSan.")
        else()
            list(APPEND SANITIZERS "thread")
        endif()
    endif()

    if(ENABLE_SANITIZER_LEAK)
        list(APPEND SANITIZERS "leak")
    endif()

    if(SANITIZERS)
        list(JOIN SANITIZERS "," SANITIZER_LIST)
        target_compile_options(${target_name} PRIVATE
            -fsanitize=${SANITIZER_LIST}
            -fno-omit-frame-pointer
        )
        target_link_options(${target_name} PRIVATE
            -fsanitize=${SANITIZER_LIST}
        )
    endif()
endfunction()
