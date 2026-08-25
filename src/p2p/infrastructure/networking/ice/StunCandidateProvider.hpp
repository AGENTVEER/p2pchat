#pragma once

// src/p2p/infrastructure/networking/ice/StunCandidateProvider.hpp

#include "p2p/domain/ice/IICEAgent.hpp"

#include <string>

namespace p2p {

class StunCandidateProvider : public IICECandidateProvider {
public:
    StunCandidateProvider(std::string stunHost, std::uint16_t stunPort) noexcept
        : stunHost_{std::move(stunHost)}, stunPort_{stunPort} {}

    [[nodiscard]] Result<std::vector<ICECandidate>> gather() override;

private:
    std::string   stunHost_;
    std::uint16_t stunPort_{3478};
};

}  // namespace p2p
