#pragma once

// include/p2p/domain/group/GroupKey.hpp

#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace p2p {

/// 32-byte symmetric group key for group chat encryption.
/// Destructor zeroizes the key material.
class GroupKey {
public:
    static constexpr std::size_t KEY_SIZE = 32;

    GroupKey() noexcept = default;
    GroupKey(GroupId gId, std::array<std::byte, KEY_SIZE> kBytes, std::int32_t ver, Timestamp ts = Timestamp::now()) noexcept
        : groupId_{std::move(gId)}, keyBytes_{kBytes}, version_{ver}, createdAt_{ts} {}

    ~GroupKey() noexcept {
        volatile std::byte* p = keyBytes_.data();
        for (std::size_t i = 0; i < KEY_SIZE; ++i) p[i] = std::byte{0};
    }

    // Move-only
    GroupKey(const GroupKey&) = delete;
    GroupKey& operator=(const GroupKey&) = delete;

    GroupKey(GroupKey&& o) noexcept
        : groupId_{std::move(o.groupId_)}, keyBytes_{o.keyBytes_}, version_{o.version_}, createdAt_{o.createdAt_} {
        volatile std::byte* p = o.keyBytes_.data();
        for (std::size_t i = 0; i < KEY_SIZE; ++i) p[i] = std::byte{0};
    }

    GroupKey& operator=(GroupKey&& o) noexcept {
        if (this != &o) {
            groupId_ = std::move(o.groupId_);
            keyBytes_ = o.keyBytes_;
            version_ = o.version_;
            createdAt_ = o.createdAt_;
            volatile std::byte* p = o.keyBytes_.data();
            for (std::size_t i = 0; i < KEY_SIZE; ++i) p[i] = std::byte{0};
        }
        return *this;
    }

    [[nodiscard]] const GroupId&                         groupId() const noexcept { return groupId_; }
    [[nodiscard]] const std::array<std::byte, KEY_SIZE>& keyBytes() const noexcept { return keyBytes_; }
    [[nodiscard]] std::int32_t                           version() const noexcept { return version_; }
    [[nodiscard]] Timestamp                              createdAt() const noexcept { return createdAt_; }

private:
    GroupId                         groupId_;
    std::array<std::byte, KEY_SIZE> keyBytes_{};
    std::int32_t                    version_{1};
    Timestamp                       createdAt_{Timestamp::now()};
};

}  // namespace p2p
