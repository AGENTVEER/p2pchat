#pragma once

// include/p2p/ports/networking/ITransportFactory.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"
#include "p2p/ports/networking/ITransport.hpp"

#include <memory>

namespace p2p {

class ITransportFactory {
public:
    virtual ~ITransportFactory() noexcept = default;

    [[nodiscard]] virtual Result<std::unique_ptr<ITransport>>       create(const PeerEndpoint& endpoint) = 0;
    [[nodiscard]] virtual Result<std::unique_ptr<IServerTransport>> createServer(Transport transportType) = 0;
};

}  // namespace p2p
