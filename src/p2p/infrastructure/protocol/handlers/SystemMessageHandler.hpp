#pragma once

// src/p2p/infrastructure/protocol/handlers/SystemMessageHandler.hpp

#include "p2p/domain/protocol/IMessageHandler.hpp"
#include "p2p/infrastructure/networking/connection/ConnectionManager.hpp"

#include <memory>

namespace p2p {

class SystemMessageHandler : public IMessageHandler {
public:
    explicit SystemMessageHandler(std::shared_ptr<ConnectionManager> connectionManager) noexcept
        : connectionManager_{std::move(connectionManager)} {}

    [[nodiscard]] Result<void> handle(const PeerId& sender, const Frame& frame) override;

private:
    std::shared_ptr<ConnectionManager> connectionManager_;
};

}  // namespace p2p
