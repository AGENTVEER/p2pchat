#pragma once

#include "p2p/common/types/Types.hpp"
#include <vector>
#include <array>
#include <cstdint>

namespace p2p::networking {

struct FrameHeader {
    uint8_t version{1};
    common::MessageType type{common::MessageType::Chat};
    uint32_t payloadLength{0};
    uint32_t checksum{0};
};

struct Frame {
    FrameHeader header{};
    std::vector<uint8_t> payload{};
    std::array<uint8_t, 12> nonce{};
    std::array<uint8_t, 16> authTag{};

    [[nodiscard]] static uint32_t computeChecksum(std::span<const uint8_t> data) noexcept {
        uint32_t crc = 0xFFFFFFFF;
        for (uint8_t byte : data) {
            crc ^= byte;
            for (int i = 0; i < 8; ++i) {
                crc = (crc >> 1) ^ (0xEDB88320 & (-(crc & 1)));
            }
        }
        return ~crc;
    }
};

class IFrameCodec {
public:
    virtual ~IFrameCodec() = default;
    virtual common::Result<std::vector<uint8_t>> encode(const Frame& frame) = 0;
    virtual common::Result<Frame> decode(std::span<const uint8_t> data) = 0;
};

} // namespace p2p::networking
