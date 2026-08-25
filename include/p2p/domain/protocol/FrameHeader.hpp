#pragma once

// include/p2p/domain/protocol/FrameHeader.hpp

#include "p2p/domain/protocol/MessageType.hpp"

#include <cstdint>

namespace p2p {

/// 10-byte binary frame header:
/// [0]: version (1 byte, must be 1)
/// [1]: type (1 byte, MessageType)
/// [2..5]: payloadLength (4 bytes, uint32 big-endian)
/// [6..9]: checksum (4 bytes, CRC32 / Adler32 of payload)
struct FrameHeader {
    static constexpr std::uint8_t CURRENT_VERSION = 1;
    static constexpr std::size_t  HEADER_SIZE     = 10;
    static constexpr std::uint32_t MAX_PAYLOAD_SIZE = 16 * 1024 * 1024; // 16 MB max frame

    std::uint8_t  version{CURRENT_VERSION};
    MessageType   type{MessageType::CHAT};
    std::uint32_t payloadLength{0};
    std::uint32_t checksum{0};

    bool operator==(const FrameHeader&) const noexcept = default;
};

}  // namespace p2p
