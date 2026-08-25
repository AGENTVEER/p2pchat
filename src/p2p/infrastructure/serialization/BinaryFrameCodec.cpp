// src/p2p/infrastructure/serialization/BinaryFrameCodec.cpp

#include "p2p/infrastructure/serialization/BinaryFrameCodec.hpp"
#include "p2p/common/Error.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace p2p {

namespace {

// Standard CRC32 table
constexpr std::array<std::uint32_t, 256> generateCrcTable() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int j = 0; j < 8; ++j) {
            c = (c & 1) ? (0xEDB88320L ^ (c >> 1)) : (c >> 1);
        }
        table[i] = c;
    }
    return table;
}

constexpr auto CRC_TABLE = generateCrcTable();

}  // namespace

std::uint32_t BinaryFrameCodec::calculateCrc32(std::span<const std::byte> data) noexcept {
    std::uint32_t crc = 0xFFFFFFFF;
    for (const auto b : data) {
        const auto byte = static_cast<std::uint8_t>(b);
        crc = CRC_TABLE[(crc ^ byte) & 0xFF] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFF;
}

std::vector<std::byte> BinaryFrameCodec::encodeHeader(const FrameHeader& header) const {
    std::vector<std::byte> buf(FIXED_FRAME_HEADER_SIZE);
    buf[0] = static_cast<std::byte>(header.version);
    buf[1] = static_cast<std::byte>(header.type);

    // payloadLength big-endian
    buf[2] = static_cast<std::byte>((header.payloadLength >> 24) & 0xFF);
    buf[3] = static_cast<std::byte>((header.payloadLength >> 16) & 0xFF);
    buf[4] = static_cast<std::byte>((header.payloadLength >> 8) & 0xFF);
    buf[5] = static_cast<std::byte>(header.payloadLength & 0xFF);

    // checksum big-endian
    buf[6] = static_cast<std::byte>((header.checksum >> 24) & 0xFF);
    buf[7] = static_cast<std::byte>((header.checksum >> 16) & 0xFF);
    buf[8] = static_cast<std::byte>((header.checksum >> 8) & 0xFF);
    buf[9] = static_cast<std::byte>(header.checksum & 0xFF);

    return buf;
}

Result<FrameHeader> BinaryFrameCodec::decodeHeader(std::span<const std::byte> data) const {
    if (data.size() < FIXED_FRAME_HEADER_SIZE) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Header too short"));
    }

    const auto version = static_cast<std::uint8_t>(data[0]);
    if (version != FrameHeader::CURRENT_VERSION) {
        return std::unexpected(Error::make(ErrorCode::InvalidFrameVersion, "Unsupported frame version: " + std::to_string(version)));
    }

    const auto typeVal = static_cast<std::uint8_t>(data[1]);
    if (typeVal > static_cast<std::uint8_t>(MessageType::REKEY)) {
        return std::unexpected(Error::make(ErrorCode::InvalidMessageType, "Unknown message type: " + std::to_string(typeVal)));
    }

    FrameHeader header;
    header.version = version;
    header.type = static_cast<MessageType>(typeVal);

    header.payloadLength = (static_cast<std::uint32_t>(data[2]) << 24) |
                           (static_cast<std::uint32_t>(data[3]) << 16) |
                           (static_cast<std::uint32_t>(data[4]) << 8)  |
                            static_cast<std::uint32_t>(data[5]);

    if (header.payloadLength > FrameHeader::MAX_PAYLOAD_SIZE) {
        return std::unexpected(Error::make(ErrorCode::FrameTooLarge, "Frame payload exceeds maximum size limit"));
    }

    header.checksum = (static_cast<std::uint32_t>(data[6]) << 24) |
                      (static_cast<std::uint32_t>(data[7]) << 16) |
                      (static_cast<std::uint32_t>(data[8]) << 8)  |
                       static_cast<std::uint32_t>(data[9]);

    return header;
}

Result<std::vector<std::byte>> BinaryFrameCodec::encode(const Frame& frame) const {
    FrameHeader hdr = frame.header;
    hdr.payloadLength = static_cast<std::uint32_t>(frame.payload.size());
    hdr.checksum = calculateCrc32(frame.payload);

    std::vector<std::byte> out;
    out.reserve(TOTAL_OVERHEAD + frame.payload.size());

    // 1. Header (10 bytes)
    const auto hdrBytes = encodeHeader(hdr);
    out.insert(out.end(), hdrBytes.begin(), hdrBytes.end());

    // 2. Nonce (24 bytes)
    out.insert(out.end(), frame.nonce.begin(), frame.nonce.end());

    // 3. AuthTag (16 bytes)
    out.insert(out.end(), frame.authTag.begin(), frame.authTag.end());

    // 4. Payload
    out.insert(out.end(), frame.payload.begin(), frame.payload.end());

    return out;
}

Result<Frame> BinaryFrameCodec::decode(std::span<const std::byte> data) const {
    if (data.size() < TOTAL_OVERHEAD) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Frame data smaller than total header overhead"));
    }

    auto hdrResult = decodeHeader(data.subspan(0, FIXED_FRAME_HEADER_SIZE));
    if (!hdrResult.has_value()) {
        return std::unexpected(hdrResult.error());
    }

    const auto& hdr = *hdrResult;
    const std::size_t totalExpected = TOTAL_OVERHEAD + hdr.payloadLength;
    if (data.size() < totalExpected) {
        return std::unexpected(Error::make(ErrorCode::DeserializationFailure, "Truncated frame: expected " + std::to_string(totalExpected) + " bytes"));
    }

    Frame frame;
    frame.header = hdr;

    // Extract nonce (24 bytes)
    std::copy_n(data.data() + FIXED_FRAME_HEADER_SIZE, 24, frame.nonce.begin());

    // Extract authTag (16 bytes)
    std::copy_n(data.data() + FIXED_FRAME_HEADER_SIZE + 24, 16, frame.authTag.begin());

    // Extract payload
    const auto payloadSpan = data.subspan(TOTAL_OVERHEAD, hdr.payloadLength);
    frame.payload.assign(payloadSpan.begin(), payloadSpan.end());

    // Verify CRC32 checksum
    const auto computedCrc = calculateCrc32(frame.payload);
    if (computedCrc != hdr.checksum) {
        return std::unexpected(Error::make(ErrorCode::ProtocolViolation, "CRC32 checksum mismatch in frame payload"));
    }

    return frame;
}

}  // namespace p2p
