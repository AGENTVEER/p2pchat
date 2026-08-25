#pragma once

// include/p2p/domain/connection/IConnectionListener.hpp

#include "p2p/common/Error.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/protocol/Frame.hpp"

namespace p2p {

/// Observer interface for connection events.
class IConnectionListener {
public:
    virtual ~IConnectionListener() noexcept = default;

    virtual void onFrameReceived(const PeerId& peerId, const Frame& frame) = 0;
    virtual void onDisconnected(const PeerId& peerId) = 0;
    virtual void onError(const PeerId& peerId, const Error& error) = 0;
};

}  // namespace p2p
