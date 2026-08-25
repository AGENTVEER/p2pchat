#pragma once

// src/p2p/infrastructure/networking/ice/ICEAgent.hpp

#include "p2p/domain/ice/IICEAgent.hpp"
#include "p2p/infrastructure/networking/ice/CandidateGatherer.hpp"
#include "p2p/infrastructure/networking/ice/CandidatePairController.hpp"
#include "p2p/infrastructure/networking/ice/ConnectivityChecker.hpp"
#include "p2p/infrastructure/networking/ice/ICEStateMachine.hpp"

#include <memory>

namespace p2p {

class ICEAgent : public IICEAgent {
public:
    ICEAgent(
        CandidateGatherer       gatherer,
        CandidatePairController pairController,
        ConnectivityChecker     checker,
        ICEStateMachine         stateMachine = ICEStateMachine{}) noexcept;

    [[nodiscard]] Result<std::vector<ICECandidate>> gatherCandidates() override;
    void                                            setRemoteCandidates(std::span<const ICECandidate> candidates) override;
    [[nodiscard]] Result<std::unique_ptr<ITransport>> establish() override;

    [[nodiscard]] ICEAgentState state() const noexcept { return stateMachine_.state(); }

private:
    CandidateGatherer          gatherer_;
    CandidatePairController    pairController_;
    ConnectivityChecker        checker_;
    ICEStateMachine            stateMachine_;
    std::vector<ICECandidate>  localCandidates_;
    std::vector<ICECandidate>  remoteCandidates_;
};

}  // namespace p2p
