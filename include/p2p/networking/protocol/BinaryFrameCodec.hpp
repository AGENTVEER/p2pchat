#pragma once

#include "p2p/networking/protocol/Frame.hpp"
#include "p2p/common/result/Result.hpp"
#include <cstring>

namespace p2p::networking {

class BinaryFrameCodec : public IFrameCodec {
public:
    common::Result<std::vector<uint8_t>> encode(const Frame& frame) override {
        // Layout:
        // [1B version][1B type][4B payloadLength][4B checksum][12B nonce][16B authTag][N bytes payload]
        const size_t totalSize = 1 + 1 + 4 + 4 + 12 + 16 + frame.payload.size();
        std::vector<uint8_t> buffer(totalSize);

        buffer[0] = frame.header.version;
        buffer[1] = static_cast<uint8_t>(frame.header.type);

        uint32_t payloadLen = static_cast<uint32_t>(frame.payload.size());
        std::memcpy(buffer.data() + 2, &payloadLen, 4);

        uint32_t checksum = Frame::computeChecksum(frame.payload);
        std::memcpy(buffer.data() + 6, &checksum, 4);

        std::memcpy(buffer.data() + 10, frame.nonce.data(), 12);
        std::memcpy(buffer.data() + 22, frame.authTag.data(), 16);

        if (!frame.payload.empty()) {
            std::memcpy(buffer.data() + 38, frame.payload.data(), frame.payload.size());
        }

        return buffer;
    }

    common::Result<Frame> decode(std::span<const uint8_t> data) override {
        if (data.size() < 38) {
            return common::Error(common::ErrorCode::ProtocolViolation, "Data too short for frame header");
        }

        Frame frame;
        frame.header.version = data[0];
        frame.header.type = static_cast<common::MessageType>(data[1]);

        uint32_t payloadLen = 0;
        std::memcpy(&payloadLen, data.data() + 2, 4);
        frame.header.payloadLength = payloadLen;

        uint32_t checksum = 0;
        std::memcpy(&checksum, data.data() + 6, 4);
        frame.header.checksum = checksum;

        std::memcpy(frame.nonce.data(), data.data() + 10, 12);
        std::memcpy(frame.authTag.data(), data.data() + 22, 16);

        if (data.size() < 38 + payloadLen) {
            return common::Error(common::ErrorCode::ProtocolViolation, "Truncated frame payload");
        }

        if (payloadLen > 0) {
            frame.payload.assign(data.data() + 38, data.data() + 38 + payloadLen);
            uint32_t computed = Frame::computeChecksum(frame.payload);
            if (computed != checksum) {
                return common::Error(common::ErrorCode::ProtocolViolation, "Frame checksum mismatch");
            }
        }

        return frame;
    }
};

} // namespace p2p::networking
