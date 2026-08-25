#pragma once

// src/p2p/infrastructure/crypto/SodiumKeyDerivation.hpp

#include "p2p/domain/security/IKeyDerivation.hpp"

namespace p2p {

class SodiumKeyDerivation : public IKeyDerivation {
public:
    [[nodiscard]] Result<SessionKey> derive(
        std::span<const std::byte> sharedSecret,
        std::string_view           info) const override;
};

}  // namespace p2p
