// src/p2p/application/file_transfer/FileService.cpp

#include "p2p/application/file_transfer/FileService.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/domain/events/FileTransferUpdatedEvent.hpp"

#include <filesystem>

namespace p2p {

FileService::FileService(
    std::shared_ptr<TransferManager> transferManager,
    std::shared_ptr<IFileManager>   fileManager,
    std::shared_ptr<IChunker>       chunker,
    std::shared_ptr<EventBus>       eventBus) noexcept
    : transferManager_{std::move(transferManager)},
      fileManager_{std::move(fileManager)},
      chunker_{std::move(chunker)},
      eventBus_{std::move(eventBus)} {}

Result<TransferId> FileService::sendFile(const PeerId& peerId, std::string path) {
    if (!fileManager_->exists(path)) {
        return std::unexpected(Error::make(ErrorCode::FileNotFound, "File not found: " + path));
    }

    auto sizeRes = fileManager_->fileSize(path);
    if (!sizeRes.has_value()) return std::unexpected(sizeRes.error());

    auto totalChunks = chunker_->chunkCount(*sizeRes);
    TransferId tId = TransferId::generate();

    std::filesystem::path p{path};
    std::string filename = p.filename().string();

    FileTransfer ft{
        tId,
        peerId,
        filename,
        *sizeRes,
        totalChunks,
        "dummy_sha256",
        TransferDirection::SEND,
        TransferStatus::PENDING
    };

    auto sendRes = transferManager_->startSend(std::move(ft));
    if (!sendRes.has_value()) return std::unexpected(sendRes.error());

    if (eventBus_) {
        eventBus_->publish(FileTransferUpdatedEvent{tId, TransferStatus::ACTIVE, 0});
    }

    return tId;
}

Result<void> FileService::acceptTransfer(const TransferId& id) {
    return transferManager_->accept(id);
}

Result<void> FileService::rejectTransfer(const TransferId& id) {
    return transferManager_->reject(id);
}

Result<void> FileService::cancel(const TransferId& id) {
    transferManager_->cancel(id);
    return {};
}

Result<void> FileService::resume(const TransferId& id) {
    return transferManager_->resume(id);
}

}  // namespace p2p
