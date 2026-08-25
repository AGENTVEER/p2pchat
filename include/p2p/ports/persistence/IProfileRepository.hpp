#pragma once

// include/p2p/ports/persistence/IProfileRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/identity/IdentityProfile.hpp"

namespace p2p {

class IProfileRepository {
public:
    virtual ~IProfileRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>            save(const IdentityProfile& profile) = 0;
    [[nodiscard]] virtual Result<IdentityProfile> load() = 0;
    [[nodiscard]] virtual bool                    exists() = 0;
};

}  // namespace p2p
