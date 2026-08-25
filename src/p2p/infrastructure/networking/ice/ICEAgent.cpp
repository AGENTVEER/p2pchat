// src/p2p/infrastructure/networking/ice/ICEAgent.cpp

#include "p2p/infrastructure/networking/ice/ICEAgent.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

ICEAgent::ICEAgent(
    CandidateGatherer       gatherer,
    CandidatePairController pairController,
    ConnectivityChecker     checker,
    ICEStateMachine         stateMachine) noexcept
    : gatherer_{std::move(gatherer)},
      pairController_{std::move(pairController)},
      checker_{std::move(checker)},
      stateMachine_{std::move(stateMachine)} {}

Result<std::vector<ICECandidate>> ICEAgent::gatherCandidates() {
    stateMachine_.transition(ICEEvent::START_GATHERING);
    auto res = gatherer_.gather();
    if (!res.has_value()) {
        stateMachine_.transition(ICEEvent::ALL_FAILED);
        return std::unexpected(res.error());
    }

    localCandidates_ = *res;
    stateMachine_.transition(ICEEvent::GATHERING_COMPLETE);
    return localCandidates_;
}

void ICEAgent::setRemoteCandidates(std::span<const ICECandidate> candidates) {
    remoteCandidates_.assign(candidates.begin(), candidates.end());
}

Result<std::unique_ptr<ITransport>> ICEAgent::establish() {
    stateMachine_.transition(ICEEvent::CHECKING_STARTED);
    pairController_.formPairs(localCandidates_, remoteCandidates_);

    while (auto pairOpt = pairController_.checkList().next()) {
        auto& pair = *pairOpt;
        auto connRes = checker_.check(pair);
        if (connRes.has_value() && (*connRes)->isOpen()) {
            pairController_.checkList().markSucceeded(pair);
            stateMachine_.transition(ICEEvent::PAIR_SUCCEEDED);
            return connRes;
        } else {
            pairController_.checkList().markFailed(pair);
        }
    }

    stateMachine_.transition(ICEEvent::ALL_FAILED);
    return std::unexpected(Error::make(ErrorCode::ConnectionFailed, "All ICE candidate pairs failed connectivity check"));
}

}  // namespace p2p
