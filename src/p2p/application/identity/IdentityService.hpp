#pragma once

// src/p2p/application/identity/IdentityService.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/identity/ISigner.hpp"
#include "p2p/domain/identity/KeyPair.hpp"
#include "p2p/domain/identity/NodeIdentity.hpp"
#include "p2p/ports/persistence/IIdentityRepository.hpp"

#include <memory>
#include <mutex>

namespace p2p {

class IdentityService {
public:
    explicit IdentityService(
        std::shared_ptr<IIdentityRepository> repo,
        std::shared_ptr<ISigner>            signer = nullptr) noexcept;

    [[nodiscard]] Result<NodeIdentity> initialize();
    [[nodiscard]] Result<NodeIdentity> identity() const;
    [[nodiscard]] Result<KeyPair>      keyPair() const;

private:
    std::shared_ptr<IIdentityRepository> repo_;
    std::shared_ptr<ISigner>            signer_;
    mutable std::mutex                  mutex_;
    std::optional<KeyPair>              cachedKeys_;

    [[nodiscard]] static KeyPair generateNewKeyPair();
};

}  // namespace p2p
