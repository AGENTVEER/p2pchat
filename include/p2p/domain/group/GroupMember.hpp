#pragma once

// include/p2p/domain/group/GroupMember.hpp

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/group/GroupRole.hpp"

namespace p2p {

struct GroupMember {
    PeerId    peerId;
    GroupRole role{GroupRole::MEMBER};
    Timestamp joinedAt{Timestamp::now()};

    GroupMember() noexcept = default;
    GroupMember(PeerId p, GroupRole r, Timestamp j = Timestamp::now()) noexcept
        : peerId{std::move(p)}, role{r}, joinedAt{j} {}

    bool operator==(const GroupMember& o) const noexcept {
        return peerId == o.peerId;
    }
};

}  // namespace p2p
