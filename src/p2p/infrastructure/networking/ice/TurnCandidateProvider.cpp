// src/p2p/infrastructure/networking/ice/TurnCandidateProvider.cpp

#include "p2p/infrastructure/networking/ice/TurnCandidateProvider.hpp"

namespace p2p {

Result<std::vector<ICECandidate>> TurnCandidateProvider::gather() {
    std::vector<ICECandidate> candidates;
    if (!turnHost_.empty()) {
        // Relayed candidate discovered via TURN
        candidates.emplace_back(turnHost_, turnPort_, CandidateType::RELAYED, "UDP", 16777215, "relay1");
    }
    return candidates;
}

}  // namespace p2p
