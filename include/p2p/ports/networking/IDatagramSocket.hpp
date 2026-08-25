#pragma once

// include/p2p/ports/networking/IDatagramSocket.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace p2p {

class IDatagramListener {
public:
    virtual ~IDatagramListener() noexcept = default;

    virtual void onDatagramReceived(const PeerEndpoint& endpoint, std::span<const std::byte> data) = 0;
};

class IDatagramSocket {
public:
    virtual ~IDatagramSocket() noexcept = default;

    [[nodiscard]] virtual Result<void> bind(std::uint16_t port) = 0;
    [[nodiscard]] virtual Result<void> sendTo(const PeerEndpoint& endpoint, std::span<const std::byte> data) = 0;
    virtual void                       setDatagramListener(std::shared_ptr<IDatagramListener> listener) = 0;
    virtual void                       close() = 0;
    [[nodiscard]] virtual bool         isBound() const noexcept = 0;
    [[nodiscard]] virtual std::uint16_t boundPort() const noexcept = 0;
};

}  // namespace p2p
