#pragma once

// include/p2p/domain/group/GroupRole.hpp

#include <cstdint>
#include <string_view>

namespace p2p {

enum class GroupRole : std::uint8_t {
    OWNER  = 0,
    MEMBER = 1,
};

[[nodiscard]] constexpr std::string_view toString(GroupRole r) noexcept {
    switch (r) {
        case GroupRole::OWNER:  return "OWNER";
        case GroupRole::MEMBER: return "MEMBER";
        default:                return "UNKNOWN";
    }
}

}  // namespace p2p
