#pragma once

// include/p2p/domain/ice/IICEAgent.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/ice/ICECandidate.hpp"
#include "p2p/ports/networking/ITransport.hpp"

#include <memory>
#include <span>
#include <vector>

namespace p2p {

class IICECandidateProvider {
public:
    virtual ~IICECandidateProvider() noexcept = default;

    [[nodiscard]] virtual Result<std::vector<ICECandidate>> gather() = 0;
};

class ICandidatePrioritizer {
public:
    virtual ~ICandidatePrioritizer() noexcept = default;

    [[nodiscard]] virtual std::vector<ICECandidatePair> prioritize(
        std::span<const ICECandidatePair> pairs) const = 0;
};

class IICEAgent {
public:
    virtual ~IICEAgent() noexcept = default;

    [[nodiscard]] virtual Result<std::vector<ICECandidate>> gatherCandidates() = 0;
    virtual void                                            setRemoteCandidates(std::span<const ICECandidate> candidates) = 0;
    [[nodiscard]] virtual Result<std::unique_ptr<ITransport>> establish() = 0;
};

}  // namespace p2p
