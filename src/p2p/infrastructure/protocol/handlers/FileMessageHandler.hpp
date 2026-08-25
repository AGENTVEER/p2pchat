#pragma once

// src/p2p/infrastructure/protocol/handlers/FileMessageHandler.hpp

#include "p2p/domain/file_transfer/IFileService.hpp"
#include "p2p/domain/protocol/IMessageHandler.hpp"

#include <memory>

namespace p2p {

class FileMessageHandler : public IMessageHandler {
public:
    explicit FileMessageHandler(std::shared_ptr<IFileTransferReceiver> receiver) noexcept
        : receiver_{std::move(receiver)} {}

    [[nodiscard]] Result<void> handle(const PeerId& sender, const Frame& frame) override;

private:
    std::shared_ptr<IFileTransferReceiver> receiver_;
};

class FileAckMessageHandler : public IMessageHandler {
public:
    explicit FileAckMessageHandler(std::shared_ptr<IFileTransferReceiver> receiver) noexcept
        : receiver_{std::move(receiver)} {}

    [[nodiscard]] Result<void> handle(const PeerId& sender, const Frame& frame) override;

private:
    std::shared_ptr<IFileTransferReceiver> receiver_;
};

}  // namespace p2p
