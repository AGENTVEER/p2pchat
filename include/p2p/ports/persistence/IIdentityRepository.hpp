#pragma once

// include/p2p/ports/persistence/IIdentityRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/identity/KeyPair.hpp"

namespace p2p {

/// Persistence port for the node's own key pair.
/// Infrastructure: SqliteIdentityRepository
class IIdentityRepository {
public:
    virtual ~IIdentityRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>    save(const KeyPair& keys) = 0;
    [[nodiscard]] virtual Result<KeyPair> load() = 0;
    [[nodiscard]] virtual bool            exists() = 0;
};

}  // namespace p2p
