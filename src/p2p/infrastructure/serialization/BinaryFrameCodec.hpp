#pragma once

// src/p2p/infrastructure/serialization/BinaryFrameCodec.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/protocol/Frame.hpp"
#include "p2p/domain/protocol/IFrameCodec.hpp"

namespace p2p {

/// High performance, length-safe binary frame codec.
/// Frame wire layout:
/// [0]: version (1 byte, must be 1)
/// [1]: type (1 byte, MessageType)
/// [2..5]: payloadLength (4 bytes, uint32 big endian)
/// [6..9]: checksum (4 bytes, CRC32 of payload)
/// [10..33]: nonce (24 bytes)
/// [34..49]: authTag (16 bytes)
/// [50..50+payloadLength-1]: payload bytes
class BinaryFrameCodec : public IFrameCodec {
public:
    static constexpr std::size_t FIXED_FRAME_HEADER_SIZE = 10; // version(1) + type(1) + len(4) + crc(4)
    static constexpr std::size_t CRYPTO_HEADER_SIZE      = 24 + 16; // nonce(24) + tag(16)
    static constexpr std::size_t TOTAL_OVERHEAD          = FIXED_FRAME_HEADER_SIZE + CRYPTO_HEADER_SIZE;

    [[nodiscard]] Result<std::vector<std::byte>> encode(const Frame& frame) const override;
    [[nodiscard]] Result<Frame>                  decode(std::span<const std::byte> data) const override;
    [[nodiscard]] std::vector<std::byte>        encodeHeader(const FrameHeader& header) const override;
    [[nodiscard]] Result<FrameHeader>            decodeHeader(std::span<const std::byte> data) const override;

    [[nodiscard]] static std::uint32_t calculateCrc32(std::span<const std::byte> data) noexcept;
};

}  // namespace p2p
