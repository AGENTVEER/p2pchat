#pragma once

// src/p2p/infrastructure/networking/ice/CandidateGatherer.hpp

#include "p2p/domain/ice/IICEAgent.hpp"

#include <memory>
#include <vector>

namespace p2p {

class CandidateGatherer {
public:
    CandidateGatherer() = default;

    void addProvider(std::shared_ptr<IICECandidateProvider> p);
    [[nodiscard]] Result<std::vector<ICECandidate>> gather();

private:
    std::vector<std::shared_ptr<IICECandidateProvider>> providers_;
};

}  // namespace p2p
