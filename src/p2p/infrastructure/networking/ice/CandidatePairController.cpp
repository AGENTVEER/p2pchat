// src/p2p/infrastructure/networking/ice/CandidatePairController.cpp

#include "p2p/infrastructure/networking/ice/CandidatePairController.hpp"
#include "p2p/common/Error.hpp"

#include <algorithm>

namespace p2p {

void ICECheckList::addPair(ICECandidatePair pair) {
    pairs_.push_back(std::move(pair));
}

void ICECheckList::sortByPriority(const ICandidatePrioritizer& prioritizer) {
    pairs_ = prioritizer.prioritize(pairs_);
    currentIndex_ = 0;
}

std::optional<ICECandidatePair> ICECheckList::next() {
    if (currentIndex_ < pairs_.size()) {
        return pairs_[currentIndex_++];
    }
    return std::nullopt;
}

void ICECheckList::markSucceeded(const ICECandidatePair& pair) {
    for (auto& p : pairs_) {
        if (p == pair) {
            p.state = CandidatePairState::SUCCEEDED;
            p.nominated = true;
            break;
        }
    }
}

void ICECheckList::markFailed(const ICECandidatePair& pair) {
    for (auto& p : pairs_) {
        if (p == pair) {
            p.state = CandidatePairState::FAILED;
            break;
        }
    }
}

CandidatePairController::CandidatePairController(std::shared_ptr<ICandidatePrioritizer> prioritizer) noexcept
    : prioritizer_{std::move(prioritizer)} {}

void CandidatePairController::formPairs(
    std::span<const ICECandidate> local,
    std::span<const ICECandidate> remote) {
    checklist_ = ICECheckList{};

    for (const auto& l : local) {
        for (const auto& r : remote) {
            // RFC 5245 candidate pair priority computation
            std::uint64_t g = l.priority;
            std::uint64_t d = r.priority;
            std::uint64_t pairPriority = (std::min(g, d) << 32) + (2 * std::max(g, d)) + (g > d ? 1 : 0);

            ICECandidatePair pair{l, r, pairPriority};
            pair.state = CandidatePairState::WAITING;
            checklist_.addPair(std::move(pair));
        }
    }

    if (prioritizer_) {
        checklist_.sortByPriority(*prioritizer_);
    }
}

Result<ICECandidatePair> CandidatePairController::selectBest() {
    auto next = checklist_.next();
    if (!next.has_value()) {
        return std::unexpected(Error::make(ErrorCode::NotFound, "No candidate pairs formed"));
    }
    return *next;
}

}  // namespace p2p
