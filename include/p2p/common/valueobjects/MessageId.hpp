#pragma once

// include/p2p/common/valueobjects/MessageId.hpp

#include "p2p/common/valueobjects/Uuid.hpp"
#include <functional>

namespace p2p {

struct MessageId : detail::Uuid16<MessageId> {
    using Uuid16::Uuid16;
    [[nodiscard]] static MessageId generate();
};

}  // namespace p2p

template <>
struct std::hash<p2p::MessageId> {
    std::size_t operator()(const p2p::MessageId& id) const noexcept {
        std::size_t seed = 0;
        for (auto b : id.value) {
            seed ^= static_cast<std::size_t>(b)
                    + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        }
        return seed;
    }
};
