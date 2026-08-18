function(p2p_generate_protobufs PROTO_HDRS PROTO_SRCS)
    set(PROTO_FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/common.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/identity.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/peer.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/messaging.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/delivery.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/group.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/file_transfer.proto
        ${CMAKE_CURRENT_SOURCE_DIR}/proto/dht.proto
    )

    protobuf_generate_cpp(SRCS HDRS 
        PROTOC_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/proto"
        ${PROTO_FILES}
    )

    set(${PROTO_HDRS} ${HDRS} PARENT_SCOPE)
    set(${PROTO_SRCS} ${SRCS} PARENT_SCOPE)
endfunction()
