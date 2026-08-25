#pragma once
#include "p2p/common/valueobjects/Uuid.hpp"
#include <functional>
namespace p2p {
struct TransferId : detail::Uuid16<TransferId> {
    using Uuid16::Uuid16;
    [[nodiscard]] static TransferId generate();
};
}
template <> struct std::hash<p2p::TransferId> {
    std::size_t operator()(const p2p::TransferId& id) const noexcept {
        std::size_t seed = 0;
        for (auto b : id.value) seed ^= static_cast<std::size_t>(b) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        return seed;
    }
};
