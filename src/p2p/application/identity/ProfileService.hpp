#pragma once

// src/p2p/application/identity/ProfileService.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/identity/IdentityProfile.hpp"
#include "p2p/ports/persistence/IProfileRepository.hpp"

#include <memory>

namespace p2p {

class ProfileService {
public:
    explicit ProfileService(std::shared_ptr<IProfileRepository> repo) noexcept
        : repo_{std::move(repo)} {}

    [[nodiscard]] Result<IdentityProfile> get() const { return repo_->load(); }
    [[nodiscard]] Result<void>            set(const IdentityProfile& profile) { return repo_->save(profile); }

private:
    std::shared_ptr<IProfileRepository> repo_;
};

}  // namespace p2p
