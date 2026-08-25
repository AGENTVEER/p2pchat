#pragma once

// include/p2p/domain/protocol/IFrameCodec.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/protocol/Frame.hpp"

#include <span>
#include <vector>

namespace p2p {

/// Port interface for encoding and decoding Frame objects to and from byte streams.
class IFrameCodec {
public:
    virtual ~IFrameCodec() noexcept = default;

    [[nodiscard]] virtual Result<std::vector<std::byte>> encode(const Frame& frame) const = 0;
    [[nodiscard]] virtual Result<Frame>                  decode(std::span<const std::byte> data) const = 0;
    [[nodiscard]] virtual std::vector<std::byte>        encodeHeader(const FrameHeader& header) const = 0;
    [[nodiscard]] virtual Result<FrameHeader>            decodeHeader(std::span<const std::byte> data) const = 0;
};

}  // namespace p2p
