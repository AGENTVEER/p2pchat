#pragma once

// include/p2p/domain/connection/IFrameSender.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/protocol/Frame.hpp"

namespace p2p {

/// Port interface for sending protocol frames to a peer.
class IFrameSender {
public:
    virtual ~IFrameSender() noexcept = default;

    [[nodiscard]] virtual Result<void> send(const PeerId& peerId, const Frame& frame) = 0;
};

}  // namespace p2p
