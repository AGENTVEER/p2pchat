// src/p2p/application/file_transfer/TransferManager.cpp

#include "p2p/application/file_transfer/TransferManager.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

#include "file_transfer.pb.h"
#include <sodium.h>

namespace p2p {

TransferManager::TransferManager(
    std::shared_ptr<IFileStorage>            storage,
    std::shared_ptr<IFileManager>            fileManager,
    std::shared_ptr<IChunker>                chunker,
    std::shared_ptr<IFrameSender>            frameSender,
    std::shared_ptr<IFileTransferRepository> repo,
    std::shared_ptr<TaskExecutor>            executor,
    std::uint32_t                            maxInFlightChunks) noexcept
    : storage_{std::move(storage)},
      fileManager_{std::move(fileManager)},
      chunker_{std::move(chunker)},
      frameSender_{std::move(frameSender)},
      repo_{std::move(repo)},
      executor_{std::move(executor)},
      maxInFlightChunks_{maxInFlightChunks} {}

Result<void> TransferManager::startSend(FileTransfer transfer) {
    auto id = transfer.transferId();
    auto peerId = transfer.peerId();
    auto ptr = std::make_shared<FileTransfer>(std::move(transfer));

    {
        std::lock_guard lock(mutex_);
        active_[id] = ptr;
        inFlightCount_[id] = 0;
    }

    if (repo_) (void)repo_->save(*ptr);

    // Send FILE_OFFER frame
    FileOffer offer{id, ptr->fileName(), ptr->fileSize(), ptr->totalChunks(), ptr->sha256()};
    auto offerSerialized = ProtoConverter::serializeFileOffer(offer);
    if (!offerSerialized.has_value()) return std::unexpected(offerSerialized.error());

    Frame frame;
    frame.header.type = MessageType::FILE_OFFER;
    frame.payload = std::move(*offerSerialized);

    return frameSender_->send(peerId, frame);
}

Result<void> TransferManager::handleOffer(const PeerId& sender, const FileOffer& offer) {
    FileTransfer transfer{
        offer.transferId,
        sender,
        offer.fileName,
        offer.fileSize,
        offer.totalChunks,
        offer.sha256,
        TransferDirection::RECEIVE,
        TransferStatus::PENDING
    };

    auto ptr = std::make_shared<FileTransfer>(std::move(transfer));
    {
        std::lock_guard lock(mutex_);
        active_[offer.transferId] = ptr;
    }

    if (repo_) (void)repo_->save(*ptr);
    return {};
}

Result<void> TransferManager::accept(const TransferId& transferId) {
    std::shared_ptr<FileTransfer> ptr;
    {
        std::lock_guard lock(mutex_);
        auto it = active_.find(transferId);
        if (it != active_.end()) ptr = it->second;
    }

    if (!ptr) {
        return std::unexpected(Error::make(ErrorCode::NotFound, "Transfer not found"));
    }

    (void)ptr->transition(TransferEvent::START);
    if (repo_) (void)repo_->updateStatus(transferId, TransferStatus::ACTIVE);

    proto::FileControlProto ctrl;
    ctrl.set_transfer_id(transferId.value.data(), 16);
    ctrl.set_action(proto::FileControlProto::ACCEPT);

    std::string out;
    ctrl.SerializeToString(&out);

    Frame frame;
    frame.header.type = MessageType::FILE_CHUNK_ACK;
    frame.payload = std::vector<std::byte>(
        reinterpret_cast<const std::byte*>(out.data()),
        reinterpret_cast<const std::byte*>(out.data() + out.size())
    );

    return frameSender_->send(ptr->peerId(), frame);
}

Result<void> TransferManager::reject(const TransferId& transferId) {
    std::shared_ptr<FileTransfer> ptr;
    {
        std::lock_guard lock(mutex_);
        auto it = active_.find(transferId);
        if (it != active_.end()) {
            ptr = it->second;
            active_.erase(it);
        }
    }

    if (ptr) {
        (void)ptr->transition(TransferEvent::CANCEL);
        if (repo_) (void)repo_->updateStatus(transferId, TransferStatus::ABORTED);
    }
    return {};
}

void TransferManager::cancel(const TransferId& transferId) {
    (void)reject(transferId);
}

Result<void> TransferManager::resume(const TransferId& transferId) {
    std::shared_ptr<FileTransfer> ptr;
    {
        std::lock_guard lock(mutex_);
        auto it = active_.find(transferId);
        if (it != active_.end()) ptr = it->second;
    }

    if (!ptr && repo_) {
        auto dbFt = repo_->getById(transferId);
        if (dbFt.has_value()) {
            ptr = std::make_shared<FileTransfer>(std::move(*dbFt));
            std::lock_guard lock(mutex_);
            active_[transferId] = ptr;
        }
    }

    if (!ptr) {
        return std::unexpected(Error::make(ErrorCode::NotFound, "Transfer not found"));
    }

    (void)ptr->transition(TransferEvent::RESUME);
    if (ptr->direction() == TransferDirection::SEND) {
        enqueueChunkTasks(ptr);
    }
    return {};
}

void TransferManager::enqueueChunkTasks(std::shared_ptr<FileTransfer> transfer) {
    if (!transfer || !executor_) return;

    auto id = transfer->transferId();
    auto total = transfer->totalChunks();

    std::lock_guard lock(mutex_);
    auto& inFlight = inFlightCount_[id];

    for (std::uint32_t i = 0; i < total && inFlight < maxInFlightChunks_; ++i) {
        if (!transfer->chunkBitfield().isReceived(i)) {
            ++inFlight;
            executor_->submit([this, transfer, i] {
                auto readerRes = storage_->openRead(transfer->fileName());
                if (!readerRes.has_value()) return;

                auto chunkDataRes = chunker_->readChunk(**readerRes, i);
                if (!chunkDataRes.has_value()) return;

                FileChunk chunk{transfer->transferId(), i, std::move(*chunkDataRes)};
                auto chunkSer = ProtoConverter::serializeFileChunk(chunk);
                if (chunkSer.has_value()) {
                    Frame frame;
                    frame.header.type = MessageType::FILE_CHUNK;
                    frame.payload = std::move(*chunkSer);
                    (void)frameSender_->send(transfer->peerId(), frame);
                }
            });
        }
    }
}

Result<void> TransferManager::handleChunk(const PeerId& sender, const FileChunk& chunk) {
    std::shared_ptr<FileTransfer> ptr;
    {
        std::lock_guard lock(mutex_);
        auto it = active_.find(chunk.transferId);
        if (it != active_.end()) ptr = it->second;
    }

    if (!ptr) {
        return std::unexpected(Error::make(ErrorCode::NotFound, "Transfer not found"));
    }

    // Write chunk to storage
    auto writerRes = storage_->openWrite(ptr->fileName());
    if (!writerRes.has_value()) return std::unexpected(writerRes.error());

    const std::uint64_t offset = static_cast<std::uint64_t>(chunk.index) * chunker_->chunkSize();
    auto writeRes = (*writerRes)->write(offset, chunk.data);
    if (!writeRes.has_value()) return writeRes;

    ptr->markChunkReceived(chunk.index);
    if (repo_) (void)repo_->updateBitfield(chunk.transferId, ptr->chunkBitfield());

    // Send ACK back to sender
    proto::FileChunkAckProto ackProto;
    ackProto.set_transfer_id(chunk.transferId.value.data(), 16);
    ackProto.set_index(chunk.index);

    std::string out;
    ackProto.SerializeToString(&out);

    Frame ackFrame;
    ackFrame.header.type = MessageType::FILE_CHUNK_ACK;
    ackFrame.payload = std::vector<std::byte>(
        reinterpret_cast<const std::byte*>(out.data()),
        reinterpret_cast<const std::byte*>(out.data() + out.size())
    );

    (void)frameSender_->send(sender, ackFrame);

    if (ptr->isComplete()) {
        (void)ptr->transition(TransferEvent::ALL_CHUNKS_DONE);
        (void)ptr->transition(TransferEvent::VERIFIED);
        if (repo_) (void)repo_->updateStatus(chunk.transferId, TransferStatus::COMPLETE);
    }

    return {};
}

void TransferManager::handleAck(const PeerId& /*sender*/, const TransferId& transferId, std::uint32_t chunkIndex) {
    std::shared_ptr<FileTransfer> ptr;
    {
        std::lock_guard lock(mutex_);
        auto it = active_.find(transferId);
        if (it != active_.end()) {
            ptr = it->second;
            if (inFlightCount_[transferId] > 0) {
                --inFlightCount_[transferId];
            }
        }
    }

    if (ptr) {
        ptr->markChunkReceived(chunkIndex);
        if (repo_) (void)repo_->updateBitfield(transferId, ptr->chunkBitfield());

        if (ptr->isComplete()) {
            (void)ptr->transition(TransferEvent::ALL_CHUNKS_DONE);
            (void)ptr->transition(TransferEvent::VERIFIED);
            if (repo_) (void)repo_->updateStatus(transferId, TransferStatus::COMPLETE);
        } else {
            // Pump next chunks
            enqueueChunkTasks(ptr);
        }
    }
}

}  // namespace p2p
