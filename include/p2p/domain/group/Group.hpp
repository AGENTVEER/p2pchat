#pragma once

// include/p2p/domain/group/Group.hpp

#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"

#include <cstdint>
#include <string>

namespace p2p {

struct Group {
    GroupId      groupId;
    std::string  name;
    PeerId       owner;
    std::int32_t keyVersion{1};

    Group() noexcept = default;
    Group(GroupId id, std::string n, PeerId o, std::int32_t kv = 1) noexcept
        : groupId{std::move(id)}, name{std::move(n)}, owner{std::move(o)}, keyVersion{kv} {}

    bool operator==(const Group& o) const noexcept {
        return groupId == o.groupId;
    }
};

}  // namespace p2p
