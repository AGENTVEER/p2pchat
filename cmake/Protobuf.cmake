# ============================================================
# Protobuf.cmake
# Code generation for .proto files
# ============================================================

find_package(Protobuf REQUIRED)

if(Protobuf_USE_FILE)
    include(${Protobuf_USE_FILE})
endif()

set(PROTO_SOURCES "${CMAKE_SOURCE_DIR}/proto/p2p.proto")
set(PROTO_OUT_DIR "${CMAKE_BINARY_DIR}/proto_gen")

file(MAKE_DIRECTORY ${PROTO_OUT_DIR})

protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS
    ${PROTO_SOURCES}
)

# Custom target so other targets can depend on proto generation
add_library(p2p_proto STATIC
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)

target_include_directories(p2p_proto PUBLIC
    ${CMAKE_BINARY_DIR}
    ${Protobuf_INCLUDE_DIRS}
)

target_link_libraries(p2p_proto PUBLIC
    protobuf::libprotobuf
)

# Suppress warnings in generated code
if(MSVC)
    target_compile_options(p2p_proto PRIVATE /W0)
else()
    target_compile_options(p2p_proto PRIVATE -w)
endif()

message(STATUS "[Proto] Generated sources: ${PROTO_SRCS}")
