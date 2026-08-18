#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/utilities/SecureMemory.hpp"
#include <string>
#include <vector>
#include <array>

namespace p2p::domain {

struct GroupMember {
    common::PeerId peerId{};
    common::GroupRole role{common::GroupRole::Member};
    common::Timestamp joinedAt{};

    [[nodiscard]] constexpr bool operator==(const GroupMember& other) const noexcept = default;
};

struct Group {
    common::GroupId groupId{};
    std::string name;
    common::PeerId owner{};
    int keyVersion{1};

    [[nodiscard]] constexpr bool operator==(const Group& other) const noexcept = default;
};

class GroupKey {
public:
    common::GroupId groupId{};
    std::array<uint8_t, 32> keyBytes{};
    int version{1};
    common::Timestamp createdAt{};

    GroupKey() = default;
    GroupKey(const common::GroupId& gid, std::span<const uint8_t, 32> key, int ver, common::Timestamp created)
        : groupId(gid), version(ver), createdAt(created) {
        std::copy_n(key.begin(), 32, keyBytes.begin());
    }

    ~GroupKey() {
        common::SecureMemory::wipe(keyBytes.data(), keyBytes.size());
    }

    GroupKey(const GroupKey& other) = default;
    GroupKey& operator=(const GroupKey& other) = default;

    GroupKey(GroupKey&& other) noexcept
        : groupId(other.groupId), keyBytes(other.keyBytes), version(other.version), createdAt(other.createdAt) {
        common::SecureMemory::wipe(other.keyBytes.data(), other.keyBytes.size());
    }

    GroupKey& operator=(GroupKey&& other) noexcept {
        if (this != &other) {
            groupId = other.groupId;
            keyBytes = other.keyBytes;
            version = other.version;
            createdAt = other.createdAt;
            common::SecureMemory::wipe(other.keyBytes.data(), other.keyBytes.size());
        }
        return *this;
    }
};

} // namespace p2p::domain
