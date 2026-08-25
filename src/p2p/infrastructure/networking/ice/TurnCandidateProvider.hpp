#pragma once

// src/p2p/infrastructure/networking/ice/TurnCandidateProvider.hpp

#include "p2p/domain/ice/IICEAgent.hpp"

#include <string>

namespace p2p {

class TurnCandidateProvider : public IICECandidateProvider {
public:
    TurnCandidateProvider(std::string turnHost, std::uint16_t turnPort) noexcept
        : turnHost_{std::move(turnHost)}, turnPort_{turnPort} {}

    [[nodiscard]] Result<std::vector<ICECandidate>> gather() override;

private:
    std::string   turnHost_;
    std::uint16_t turnPort_{3478};
};

}  // namespace p2p
