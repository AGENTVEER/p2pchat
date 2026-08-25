#pragma once

// include/p2p/domain/protocol/IMessageHandler.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/protocol/Frame.hpp"

namespace p2p {

/// Protocol handler interface for a specific MessageType.
class IMessageHandler {
public:
    virtual ~IMessageHandler() noexcept = default;

    /// Process a received frame from a peer.
    [[nodiscard]] virtual Result<void> handle(const PeerId& sender, const Frame& frame) = 0;
};

}  // namespace p2p
