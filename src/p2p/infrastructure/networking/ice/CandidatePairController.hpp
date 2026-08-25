#pragma once

// src/p2p/infrastructure/networking/ice/CandidatePairController.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/ice/IICEAgent.hpp"

#include <memory>
#include <vector>

namespace p2p {

class ICECheckList {
public:
    void addPair(ICECandidatePair pair);
    void sortByPriority(const ICandidatePrioritizer& prioritizer);
    [[nodiscard]] std::optional<ICECandidatePair> next();
    void markSucceeded(const ICECandidatePair& pair);
    void markFailed(const ICECandidatePair& pair);
    [[nodiscard]] std::vector<ICECandidatePair> allPairs() const { return pairs_; }

private:
    std::vector<ICECandidatePair> pairs_;
    std::size_t                   currentIndex_{0};
};

class CandidatePairController {
public:
    explicit CandidatePairController(std::shared_ptr<ICandidatePrioritizer> prioritizer) noexcept;

    void formPairs(std::span<const ICECandidate> local, std::span<const ICECandidate> remote);
    [[nodiscard]] Result<ICECandidatePair> selectBest();
    ICECheckList& checkList() noexcept { return checklist_; }

private:
    ICECheckList                         checklist_;
    std::shared_ptr<ICandidatePrioritizer> prioritizer_;
};

}  // namespace p2p
