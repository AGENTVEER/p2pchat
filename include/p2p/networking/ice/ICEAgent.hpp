#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/networking/transport/TransportInterfaces.hpp"
#include <vector>
#include <memory>
#include <string>

namespace p2p::networking {

struct ICECandidate {
    std::string address;
    uint16_t port{0};
    common::CandidateType type{common::CandidateType::Host};
    std::string transport{"TCP"};
    uint32_t priority{0};
    std::string foundation;
};

class IICECandidateProvider {
public:
    virtual ~IICECandidateProvider() = default;
    virtual common::Result<std::vector<ICECandidate>> gather() = 0;
};

class IICEAgent {
public:
    virtual ~IICEAgent() = default;
    virtual common::Result<std::vector<ICECandidate>> gatherCandidates() = 0;
    virtual void setRemoteCandidates(const std::vector<ICECandidate>& candidates) = 0;
    virtual common::Result<std::unique_ptr<ITransport>> establish() = 0;
};

class ICEAgent : public IICEAgent {
public:
    explicit ICEAgent(std::shared_ptr<ITransportFactory> transportFactory)
        : transportFactory_(std::move(transportFactory)) {}

    common::Result<std::vector<ICECandidate>> gatherCandidates() override {
        // Gather local host candidates
        ICECandidate hostCand;
        hostCand.address = "127.0.0.1";
        hostCand.port = 4000;
        hostCand.type = common::CandidateType::Host;
        hostCand.priority = 1000;
        localCandidates_.push_back(hostCand);
        return localCandidates_;
    }

    void setRemoteCandidates(const std::vector<ICECandidate>& candidates) override {
        remoteCandidates_ = candidates;
    }

    common::Result<std::unique_ptr<ITransport>> establish() override {
        if (remoteCandidates_.empty()) {
            return common::Error(common::ErrorCode::NetworkError, "No remote candidates to establish ICE connection");
        }

        const auto& best = remoteCandidates_.front();
        domain::PeerEndpoint ep;
        ep.address = best.address;
        ep.port = best.port;
        ep.transport = common::Transport::Tcp;

        auto transportRes = transportFactory_->create(ep);
        if (!transportRes.isOk()) return transportRes.error();

        auto transport = std::move(transportRes.value());
        auto connRes = transport->connect(ep);
        if (!connRes.isOk()) return connRes.error();

        return transport;
    }

private:
    std::shared_ptr<ITransportFactory> transportFactory_;
    std::vector<ICECandidate> localCandidates_;
    std::vector<ICECandidate> remoteCandidates_;
};

} // namespace p2p::networking
