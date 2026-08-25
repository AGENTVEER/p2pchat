#pragma once

// src/p2p/infrastructure/crypto/SodiumHandshake.hpp

#include "p2p/domain/identity/ISigner.hpp"
#include "p2p/domain/identity/KeyPair.hpp"
#include "p2p/domain/security/ICryptoProvider.hpp"
#include "p2p/domain/security/IHandshake.hpp"
#include "p2p/domain/security/IKeyDerivation.hpp"
#include "p2p/domain/security/IKeyExchange.hpp"

#include <memory>

namespace p2p {

class SodiumHandshake : public IHandshake {
public:
    SodiumHandshake(
        std::shared_ptr<ISigner>         signer,
        std::shared_ptr<IKeyDerivation>  kdf,
        std::shared_ptr<ICryptoProvider> crypto) noexcept;

    [[nodiscard]] Result<std::unique_ptr<SecureSession>> perform(
        ITransport&   transport,
        const PeerId& peerId,
        HandshakeRole role) override;

private:
    std::shared_ptr<ISigner>         signer_;
    std::shared_ptr<IKeyDerivation>  kdf_;
    std::shared_ptr<ICryptoProvider> crypto_;
};

}  // namespace p2p
