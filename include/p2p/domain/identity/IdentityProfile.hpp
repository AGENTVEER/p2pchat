#pragma once

// include/p2p/domain/identity/IdentityProfile.hpp

#include <string>

namespace p2p {

/// User-visible profile information for a local node.
struct IdentityProfile {
    std::string alias;

    IdentityProfile() noexcept = default;
    explicit IdentityProfile(std::string a) : alias{std::move(a)} {}

    bool operator==(const IdentityProfile&) const noexcept = default;
};

}  // namespace p2p
