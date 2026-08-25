#pragma once

// include/p2p/domain/protocol/Frame.hpp

#include "p2p/domain/protocol/FrameHeader.hpp"

#include <array>
#include <cstddef>
#include <vector>

namespace p2p {

/// A decoded wire frame consisting of header, payload, and cryptographic metadata.
struct Frame {
    FrameHeader               header;
    std::vector<std::byte>    payload;
    std::array<std::byte, 24> nonce{};
    std::array<std::byte, 16> authTag{};

    Frame() noexcept = default;
    explicit Frame(FrameHeader h, std::vector<std::byte> p = {})
        : header{h}, payload{std::move(p)} {
        header.payloadLength = static_cast<std::uint32_t>(payload.size());
    }

    bool operator==(const Frame&) const noexcept = default;
};

}  // namespace p2p
