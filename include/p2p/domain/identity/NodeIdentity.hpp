#pragma once

// include/p2p/domain/identity/NodeIdentity.hpp

#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/PublicKey.hpp"

namespace p2p {

/// Immutable node identity: the public-facing PeerId + Ed25519 PublicKey.
/// No private key material. Safe to share across threads / subsystems.
struct NodeIdentity {
    PeerId    peerId;
    PublicKey publicKey;

    NodeIdentity() noexcept = default;
    NodeIdentity(PeerId id, PublicKey pk) noexcept
        : peerId{std::move(id)}, publicKey{std::move(pk)} {}

    bool operator==(const NodeIdentity&) const noexcept = default;
};

}  // namespace p2p
