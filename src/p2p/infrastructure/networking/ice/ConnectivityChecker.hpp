#pragma once

// src/p2p/infrastructure/networking/ice/ConnectivityChecker.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/ice/ICECandidate.hpp"
#include "p2p/ports/networking/ITransport.hpp"
#include "p2p/ports/networking/ITransportFactory.hpp"

#include <memory>

namespace p2p {

class ConnectivityChecker {
public:
    explicit ConnectivityChecker(std::shared_ptr<ITransportFactory> transportFactory) noexcept
        : transportFactory_{std::move(transportFactory)} {}

    [[nodiscard]] Result<std::unique_ptr<ITransport>> check(const ICECandidatePair& pair);

private:
    std::shared_ptr<ITransportFactory> transportFactory_;
};

}  // namespace p2p
