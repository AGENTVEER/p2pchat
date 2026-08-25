// src/p2p/infrastructure/networking/ice/ConnectivityChecker.cpp

#include "p2p/infrastructure/networking/ice/ConnectivityChecker.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

Result<std::unique_ptr<ITransport>> ConnectivityChecker::check(const ICECandidatePair& pair) {
    if (!transportFactory_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No transport factory for connectivity check"));
    }

    Transport tr = Transport::TCP;
    if (pair.remoteCandidate.transport == "UDP") tr = Transport::UDP;
    else if (pair.remoteCandidate.transport == "QUIC") tr = Transport::QUIC;

    PeerEndpoint ep{pair.remoteCandidate.address, pair.remoteCandidate.port, tr};
    return transportFactory_->create(ep);
}

}  // namespace p2p
