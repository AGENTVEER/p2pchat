// src/p2p/infrastructure/networking/ice/CandidateGatherer.cpp

#include "p2p/infrastructure/networking/ice/CandidateGatherer.hpp"

namespace p2p {

void CandidateGatherer::addProvider(std::shared_ptr<IICECandidateProvider> p) {
    if (p) providers_.push_back(std::move(p));
}

Result<std::vector<ICECandidate>> CandidateGatherer::gather() {
    std::vector<ICECandidate> allCandidates;
    for (const auto& provider : providers_) {
        auto res = provider->gather();
        if (res.has_value()) {
            allCandidates.insert(allCandidates.end(), res->begin(), res->end());
        }
    }
    return allCandidates;
}

}  // namespace p2p
