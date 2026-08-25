#pragma once

// src/p2p/application/file_transfer/TransferManager.hpp

#include "p2p/application/events/TaskExecutor.hpp"
#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/domain/connection/IFrameSender.hpp"
#include "p2p/domain/file_transfer/FileChunk.hpp"
#include "p2p/domain/file_transfer/FileOffer.hpp"
#include "p2p/domain/file_transfer/FileTransfer.hpp"
#include "p2p/domain/file_transfer/IChunker.hpp"
#include "p2p/domain/file_transfer/IFileService.hpp"
#include "p2p/ports/filesystem/IFileManager.hpp"
#include "p2p/ports/filesystem/IFileStorage.hpp"
#include "p2p/ports/persistence/IFileTransferRepository.hpp"

#include <map>
#include <memory>
#include <mutex>

namespace p2p {

class TransferManager : public IFileTransferReceiver {
public:
    TransferManager(
        std::shared_ptr<IFileStorage>            storage,
        std::shared_ptr<IFileManager>            fileManager,
        std::shared_ptr<IChunker>                chunker,
        std::shared_ptr<IFrameSender>            frameSender,
        std::shared_ptr<IFileTransferRepository> repo,
        std::shared_ptr<TaskExecutor>            executor,
        std::uint32_t                            maxInFlightChunks = 50) noexcept;

    [[nodiscard]] Result<void> startSend(FileTransfer transfer);
    [[nodiscard]] Result<void> handleOffer(const PeerId& sender, const FileOffer& offer) override;
    [[nodiscard]] Result<void> handleChunk(const PeerId& sender, const FileChunk& chunk) override;
    void                       handleAck(const PeerId& sender, const TransferId& transferId, std::uint32_t chunkIndex) override;

    [[nodiscard]] Result<void> accept(const TransferId& transferId);
    [[nodiscard]] Result<void> reject(const TransferId& transferId);
    void                       cancel(const TransferId& transferId);
    [[nodiscard]] Result<void> resume(const TransferId& transferId);

private:
    std::shared_ptr<IFileStorage>            storage_;
    std::shared_ptr<IFileManager>            fileManager_;
    std::shared_ptr<IChunker>                chunker_;
    std::shared_ptr<IFrameSender>            frameSender_;
    std::shared_ptr<IFileTransferRepository> repo_;
    std::shared_ptr<TaskExecutor>            executor_;
    std::uint32_t                            maxInFlightChunks_{50};

    mutable std::mutex                       mutex_;
    std::map<TransferId, std::shared_ptr<FileTransfer>> active_;
    std::map<TransferId, std::uint32_t>      inFlightCount_;

    void enqueueChunkTasks(std::shared_ptr<FileTransfer> transfer);
};

}  // namespace p2p
