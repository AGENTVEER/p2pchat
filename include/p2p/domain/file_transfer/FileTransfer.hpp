#pragma once

// include/p2p/domain/file_transfer/FileTransfer.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/domain/file_transfer/ChunkBitfield.hpp"
#include "p2p/domain/file_transfer/FileTransferStateMachine.hpp"
#include "p2p/domain/file_transfer/TransferStatus.hpp"

#include <cstdint>
#include <mutex>
#include <string>

namespace p2p {

/// Represents an active or paused file transfer.
/// Thread safety: Internally synchronized by a mutex protecting state transitions and bitfield updates.
class FileTransfer {
public:
    FileTransfer(
        TransferId        transferId,
        PeerId            peerId,
        std::string       fileName,
        std::uint64_t     fileSize,
        std::uint32_t     totalChunks,
        std::string       sha256,
        TransferDirection direction,
        TransferStatus    initialStatus = TransferStatus::PENDING) noexcept;

    // Move & copy
    FileTransfer(const FileTransfer& other);
    FileTransfer& operator=(const FileTransfer& other);
    FileTransfer(FileTransfer&& other) noexcept;
    FileTransfer& operator=(FileTransfer&& other) noexcept;

    [[nodiscard]] TransferId        transferId() const noexcept;
    [[nodiscard]] PeerId            peerId() const noexcept;
    [[nodiscard]] std::string       fileName() const;
    [[nodiscard]] std::uint64_t     fileSize() const noexcept;
    [[nodiscard]] std::uint32_t     totalChunks() const noexcept;
    [[nodiscard]] std::string       sha256() const;
    [[nodiscard]] TransferDirection direction() const noexcept;
    [[nodiscard]] TransferStatus    status() const noexcept;

    [[nodiscard]] bool          isComplete() const noexcept;
    [[nodiscard]] ChunkBitfield chunkBitfield() const;
    [[nodiscard]] std::uint32_t chunksReceived() const noexcept;

    Result<void> transition(TransferEvent event) noexcept;
    void         markChunkReceived(std::uint32_t index) noexcept;
    void         setBitfield(ChunkBitfield bitfield) noexcept;

private:
    mutable std::mutex       mutex_;
    TransferId               transferId_;
    PeerId                   peerId_;
    std::string              fileName_;
    std::uint64_t            fileSize_{0};
    std::uint32_t            totalChunks_{0};
    ChunkBitfield            chunkBitfield_;
    std::string              sha256_;
    TransferDirection        direction_{TransferDirection::SEND};
    FileTransferStateMachine stateMachine_;
};

}  // namespace p2p
