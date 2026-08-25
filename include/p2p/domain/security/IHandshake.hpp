#pragma once

// include/p2p/domain/security/IHandshake.hpp
// Port interface for cryptographic handshake (initiator and responder roles).

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"

#include <memory>

namespace p2p {

class ITransport;
class SecureSession;

enum class HandshakeRole {
    INITIATOR,
    RESPONDER,
};

/// Handshake interface for mutual authentication and session establishment.
class IHandshake {
public:
    virtual ~IHandshake() noexcept = default;

    /// Perform handshake over the given transport.
    /// In RESPONDER role, peerId may initially be empty/zero and populated upon authentication.
    [[nodiscard]] virtual Result<std::unique_ptr<SecureSession>> perform(
        ITransport&   transport,
        const PeerId& peerId,
        HandshakeRole role) = 0;
};

}  // namespace p2p
