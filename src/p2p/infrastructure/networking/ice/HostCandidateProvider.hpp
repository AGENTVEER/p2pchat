#pragma once

// src/p2p/infrastructure/networking/ice/HostCandidateProvider.hpp

#include "p2p/domain/ice/IICEAgent.hpp"

#include <boost/asio.hpp>

namespace p2p {

class HostCandidateProvider : public IICECandidateProvider {
public:
    explicit HostCandidateProvider(std::uint16_t localPort = 0) noexcept
        : localPort_{localPort} {}

    [[nodiscard]] Result<std::vector<ICECandidate>> gather() override;

private:
    std::uint16_t localPort_{0};
};

}  // namespace p2p
