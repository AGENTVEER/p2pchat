// src/p2p/infrastructure/networking/ice/HostCandidateProvider.cpp

#include "p2p/infrastructure/networking/ice/HostCandidateProvider.hpp"

namespace p2p {

Result<std::vector<ICECandidate>> HostCandidateProvider::gather() {
    std::vector<ICECandidate> candidates;

    // Local host candidate (127.0.0.1 and interface addresses)
    candidates.emplace_back("127.0.0.1", localPort_, CandidateType::HOST, "TCP", 2130706431, "host1");

    return candidates;
}

}  // namespace p2p
