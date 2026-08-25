#pragma once

// src/p2p/infrastructure/networking/ice/DefaultPrioritizer.hpp

#include "p2p/domain/ice/IICEAgent.hpp"

namespace p2p {

/// Default ICE candidate pair prioritizer:
/// host > server-reflexive > peer-reflexive > relayed
class DefaultPrioritizer : public ICandidatePrioritizer {
public:
    [[nodiscard]] std::vector<ICECandidatePair> prioritize(
        std::span<const ICECandidatePair> pairs) const override;
};

class PreferRelayPrioritizer : public ICandidatePrioritizer {
public:
    [[nodiscard]] std::vector<ICECandidatePair> prioritize(
        std::span<const ICECandidatePair> pairs) const override;
};

}  // namespace p2p
