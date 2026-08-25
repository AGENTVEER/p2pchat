// src/p2p/infrastructure/networking/ice/StunCandidateProvider.cpp

#include "p2p/infrastructure/networking/ice/StunCandidateProvider.hpp"

namespace p2p {

Result<std::vector<ICECandidate>> StunCandidateProvider::gather() {
    std::vector<ICECandidate> candidates;
    if (!stunHost_.empty()) {
        // Server reflexive candidate discovered via STUN
        candidates.emplace_back(stunHost_, stunPort_, CandidateType::SERVER_REFLEXIVE, "UDP", 1694498815, "srflx1");
    }
    return candidates;
}

}  // namespace p2p
