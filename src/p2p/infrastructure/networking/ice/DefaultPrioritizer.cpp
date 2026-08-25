// src/p2p/infrastructure/networking/ice/DefaultPrioritizer.cpp

#include "p2p/infrastructure/networking/ice/DefaultPrioritizer.hpp"

#include <algorithm>

namespace p2p {

std::vector<ICECandidatePair> DefaultPrioritizer::prioritize(
    std::span<const ICECandidatePair> pairs) const {
    std::vector<ICECandidatePair> sorted(pairs.begin(), pairs.end());
    std::sort(sorted.begin(), sorted.end(), [](const ICECandidatePair& a, const ICECandidatePair& b) {
        return a.priority > b.priority;
    });
    return sorted;
}

std::vector<ICECandidatePair> PreferRelayPrioritizer::prioritize(
    std::span<const ICECandidatePair> pairs) const {
    std::vector<ICECandidatePair> sorted(pairs.begin(), pairs.end());
    std::sort(sorted.begin(), sorted.end(), [](const ICECandidatePair& a, const ICECandidatePair& b) {
        if (a.localCandidate.type == CandidateType::RELAYED && b.localCandidate.type != CandidateType::RELAYED) {
            return true;
        }
        return a.priority > b.priority;
    });
    return sorted;
}

}  // namespace p2p
