#pragma once

// src/p2p/application/file_transfer/FileService.hpp

#include "p2p/application/events/EventBus.hpp"
#include "p2p/application/file_transfer/TransferManager.hpp"
#include "p2p/domain/file_transfer/IFileService.hpp"
#include "p2p/ports/filesystem/IFileManager.hpp"

#include <memory>

namespace p2p {

class FileService : public IFileService {
public:
    FileService(
        std::shared_ptr<TransferManager> transferManager,
        std::shared_ptr<IFileManager>   fileManager,
        std::shared_ptr<IChunker>       chunker,
        std::shared_ptr<EventBus>       eventBus) noexcept;

    [[nodiscard]] Result<TransferId> sendFile(const PeerId& peerId, std::string path) override;
    [[nodiscard]] Result<void>       acceptTransfer(const TransferId& id) override;
    [[nodiscard]] Result<void>       rejectTransfer(const TransferId& id) override;
    [[nodiscard]] Result<void>       cancel(const TransferId& id) override;
    [[nodiscard]] Result<void>       resume(const TransferId& id) override;

    [[nodiscard]] std::shared_ptr<TransferManager> transferManager() const noexcept { return transferManager_; }

private:
    std::shared_ptr<TransferManager> transferManager_;
    std::shared_ptr<IFileManager>   fileManager_;
    std::shared_ptr<IChunker>       chunker_;
    std::shared_ptr<EventBus>       eventBus_;
};

}  // namespace p2p
