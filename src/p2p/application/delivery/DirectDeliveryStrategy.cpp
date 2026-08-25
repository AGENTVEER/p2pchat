// src/p2p/application/delivery/DirectDeliveryStrategy.cpp

#include "p2p/application/delivery/DirectDeliveryStrategy.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

bool DirectDeliveryStrategy::isAvailable(const PeerId& peerId) const {
    return cm_ && cm_->isConnected(peerId);
}

Result<void> DirectDeliveryStrategy::deliver(const MessageEnvelope& envelope, const PeerId& peerId) {
    if (!cm_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No connection manager"));
    }

    auto encoded = ProtoConverter::serializeEnvelope(envelope);
    if (!encoded.has_value()) {
        return std::unexpected(encoded.error());
    }

    Frame frame;
    frame.header.type = envelope.type;
    frame.payload = std::move(*encoded);

    return cm_->send(peerId, frame);
}

bool RelayDeliveryStrategy::isAvailable(const PeerId& /*peerId*/) const {
    // Relay paths can be evaluated dynamically
    return false;
}

Result<void> RelayDeliveryStrategy::deliver(const MessageEnvelope& /*envelope*/, const PeerId& /*peerId*/) {
    return std::unexpected(Error::make(ErrorCode::NetworkFailure, "No relay route available"));
}

}  // namespace p2p
