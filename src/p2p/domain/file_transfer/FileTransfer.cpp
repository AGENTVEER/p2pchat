// src/p2p/domain/file_transfer/FileTransfer.cpp

#include "p2p/domain/file_transfer/FileTransfer.hpp"

namespace p2p {

FileTransfer::FileTransfer(
    TransferId        transferId,
    PeerId            peerId,
    std::string       fileName,
    std::uint64_t     fileSize,
    std::uint32_t     totalChunks,
    std::string       sha256,
    TransferDirection direction,
    TransferStatus    initialStatus) noexcept
    : transferId_{std::move(transferId)},
      peerId_{std::move(peerId)},
      fileName_{std::move(fileName)},
      fileSize_{fileSize},
      totalChunks_{totalChunks},
      chunkBitfield_{totalChunks},
      sha256_{std::move(sha256)},
      direction_{direction},
      stateMachine_{initialStatus} {}

FileTransfer::FileTransfer(const FileTransfer& other) {
    std::lock_guard lock(other.mutex_);
    transferId_ = other.transferId_;
    peerId_ = other.peerId_;
    fileName_ = other.fileName_;
    fileSize_ = other.fileSize_;
    totalChunks_ = other.totalChunks_;
    chunkBitfield_ = other.chunkBitfield_;
    sha256_ = other.sha256_;
    direction_ = other.direction_;
    stateMachine_ = other.stateMachine_;
}

FileTransfer& FileTransfer::operator=(const FileTransfer& other) {
    if (this != &other) {
        std::scoped_lock lock(mutex_, other.mutex_);
        transferId_ = other.transferId_;
        peerId_ = other.peerId_;
        fileName_ = other.fileName_;
        fileSize_ = other.fileSize_;
        totalChunks_ = other.totalChunks_;
        chunkBitfield_ = other.chunkBitfield_;
        sha256_ = other.sha256_;
        direction_ = other.direction_;
        stateMachine_ = other.stateMachine_;
    }
    return *this;
}

FileTransfer::FileTransfer(FileTransfer&& other) noexcept {
    std::lock_guard lock(other.mutex_);
    transferId_ = std::move(other.transferId_);
    peerId_ = std::move(other.peerId_);
    fileName_ = std::move(other.fileName_);
    fileSize_ = other.fileSize_;
    totalChunks_ = other.totalChunks_;
    chunkBitfield_ = std::move(other.chunkBitfield_);
    sha256_ = std::move(other.sha256_);
    direction_ = other.direction_;
    stateMachine_ = other.stateMachine_;
}

FileTransfer& FileTransfer::operator=(FileTransfer&& other) noexcept {
    if (this != &other) {
        std::scoped_lock lock(mutex_, other.mutex_);
        transferId_ = std::move(other.transferId_);
        peerId_ = std::move(other.peerId_);
        fileName_ = std::move(other.fileName_);
        fileSize_ = other.fileSize_;
        totalChunks_ = other.totalChunks_;
        chunkBitfield_ = std::move(other.chunkBitfield_);
        sha256_ = std::move(other.sha256_);
        direction_ = other.direction_;
        stateMachine_ = other.stateMachine_;
    }
    return *this;
}

TransferId FileTransfer::transferId() const noexcept {
    std::lock_guard lock(mutex_);
    return transferId_;
}

PeerId FileTransfer::peerId() const noexcept {
    std::lock_guard lock(mutex_);
    return peerId_;
}

std::string FileTransfer::fileName() const {
    std::lock_guard lock(mutex_);
    return fileName_;
}

std::uint64_t FileTransfer::fileSize() const noexcept {
    std::lock_guard lock(mutex_);
    return fileSize_;
}

std::uint32_t FileTransfer::totalChunks() const noexcept {
    std::lock_guard lock(mutex_);
    return totalChunks_;
}

std::string FileTransfer::sha256() const {
    std::lock_guard lock(mutex_);
    return sha256_;
}

TransferDirection FileTransfer::direction() const noexcept {
    std::lock_guard lock(mutex_);
    return direction_;
}

TransferStatus FileTransfer::status() const noexcept {
    std::lock_guard lock(mutex_);
    return stateMachine_.state();
}

bool FileTransfer::isComplete() const noexcept {
    std::lock_guard lock(mutex_);
    return chunkBitfield_.isAllReceived();
}

ChunkBitfield FileTransfer::chunkBitfield() const {
    std::lock_guard lock(mutex_);
    return chunkBitfield_;
}

std::uint32_t FileTransfer::chunksReceived() const noexcept {
    std::lock_guard lock(mutex_);
    return chunkBitfield_.countReceived();
}

Result<void> FileTransfer::transition(TransferEvent event) noexcept {
    std::lock_guard lock(mutex_);
    return stateMachine_.transition(event);
}

void FileTransfer::markChunkReceived(std::uint32_t index) noexcept {
    std::lock_guard lock(mutex_);
    chunkBitfield_.markReceived(index);
}

void FileTransfer::setBitfield(ChunkBitfield bitfield) noexcept {
    std::lock_guard lock(mutex_);
    chunkBitfield_ = std::move(bitfield);
}

}  // namespace p2p
