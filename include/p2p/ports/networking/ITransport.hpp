#pragma once

// include/p2p/ports/networking/ITransport.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace p2p {

/// Bidirectional, stream-oriented asynchronous transport connection.
class ITransport {
public:
    virtual ~ITransport() noexcept = default;

    [[nodiscard]] virtual Result<void>                   connect(const PeerEndpoint& endpoint) = 0;
    [[nodiscard]] virtual Result<void>                   send(std::span<const std::byte> data) = 0;
    [[nodiscard]] virtual Result<std::vector<std::byte>> receive(std::size_t maxBytes) = 0;
    virtual void                                         close() = 0;
    [[nodiscard]] virtual bool                           isOpen() const noexcept = 0;
    [[nodiscard]] virtual PeerEndpoint                   remoteEndpoint() const = 0;
};

class IServerTransport {
public:
    virtual ~IServerTransport() noexcept = default;

    [[nodiscard]] virtual Result<void>                       listen(std::uint16_t port) = 0;
    [[nodiscard]] virtual Result<std::unique_ptr<ITransport>> accept() = 0;
    virtual void                                             close() = 0;
    [[nodiscard]] virtual bool                               isListening() const noexcept = 0;
    [[nodiscard]] virtual std::uint16_t                      listeningPort() const noexcept = 0;
};

}  // namespace p2p
