#pragma once

#include "p2p/domain/file_transfer/FileTransfer.hpp"
#include "p2p/networking/connection/Connection.hpp"
#include "p2p/persistence/repositories/Repositories.hpp"
#include "p2p/runtime/TaskExecutor.hpp"
#include "p2p/common/result/Result.hpp"
#include <fstream>
#include <filesystem>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace p2p::application {

class IFileReader {
public:
    virtual ~IFileReader() = default;
    virtual common::Result<std::vector<uint8_t>> read(uint64_t offset, uint32_t size) = 0;
    [[nodiscard]] virtual uint64_t size() const = 0;
};

class IFileWriter {
public:
    virtual ~IFileWriter() = default;
    virtual common::Result<void> write(uint64_t offset, std::span<const uint8_t> data) = 0;
    virtual void close() = 0;
};

class IFileStorage {
public:
    virtual ~IFileStorage() = default;
    virtual common::Result<std::unique_ptr<IFileReader>> openRead(std::string_view path) = 0;
    virtual common::Result<std::unique_ptr<IFileWriter>> openWrite(std::string_view path) = 0;
};

class IFileManager {
public:
    virtual ~IFileManager() = default;
    virtual common::Result<void> deleteFile(std::string_view path) = 0;
};

class LocalFileReader : public IFileReader {
public:
    explicit LocalFileReader(std::string path) : path_(std::move(path)) {
        file_.open(path_, std::ios::binary | std::ios::ate);
        if (file_.is_open()) {
            size_ = static_cast<uint64_t>(file_.tellg());
        }
    }

    common::Result<std::vector<uint8_t>> read(uint64_t offset, uint32_t size) override {
        if (!file_.is_open()) return common::Error(common::ErrorCode::TransferFailed, "File not open");
        file_.seekg(static_cast<std::streamoff>(offset));
        
        std::vector<uint8_t> buffer(size);
        file_.read(reinterpret_cast<char*>(buffer.data()), size);
        buffer.resize(static_cast<size_t>(file_.gcount()));
        return buffer;
    }

    [[nodiscard]] uint64_t size() const override { return size_; }

private:
    std::string path_;
    std::ifstream file_;
    uint64_t size_{0};
};

class LocalFileWriter : public IFileWriter {
public:
    explicit LocalFileWriter(std::string path) : path_(std::move(path)) {
        file_.open(path_, std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc);
    }

    common::Result<void> write(uint64_t offset, std::span<const uint8_t> data) override {
        if (!file_.is_open()) return common::Error(common::ErrorCode::TransferFailed, "File not open for writing");
        file_.seekp(static_cast<std::streamoff>(offset));
        file_.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        return common::Result<void>::ok();
    }

    void close() override {
        if (file_.is_open()) {
            file_.close();
        }
    }

private:
    std::string path_;
    std::fstream file_;
};

class LocalFileStorage : public IFileStorage, public IFileManager {
public:
    common::Result<std::unique_ptr<IFileReader>> openRead(std::string_view path) override {
        auto reader = std::make_unique<LocalFileReader>(std::string(path));
        if (reader->size() == 0 && !std::filesystem::exists(path)) {
            return common::Error(common::ErrorCode::NotFound, "File does not exist");
        }
        return reader;
    }

    common::Result<std::unique_ptr<IFileWriter>> openWrite(std::string_view path) override {
        return std::make_unique<LocalFileWriter>(std::string(path));
    }

    common::Result<void> deleteFile(std::string_view path) override {
        std::error_code ec;
        std::filesystem::remove(path, ec);
        if (ec) return common::Error(common::ErrorCode::TransferFailed, ec.message());
        return common::Result<void>::ok();
    }
};

class IChunker {
public:
    virtual ~IChunker() = default;
    [[nodiscard]] virtual uint32_t chunkCount(uint64_t size) const = 0;
    virtual common::Result<std::vector<uint8_t>> readChunk(IFileReader& reader, uint32_t index) = 0;
};

class FixedSizeChunker : public IChunker {
public:
    explicit FixedSizeChunker(uint32_t chunkSize = 64 * 1024) : chunkSize_(chunkSize) {}

    [[nodiscard]] uint32_t chunkCount(uint64_t size) const override {
        return static_cast<uint32_t>((size + chunkSize_ - 1) / chunkSize_);
    }

    common::Result<std::vector<uint8_t>> readChunk(IFileReader& reader, uint32_t index) override {
        uint64_t offset = static_cast<uint64_t>(index) * chunkSize_;
        return reader.read(offset, chunkSize_);
    }

private:
    uint32_t chunkSize_;
};

class IFileTransferReceiver {
public:
    virtual ~IFileTransferReceiver() = default;
    virtual common::Result<void> handleOffer(const domain::FileOffer& offer, const common::PeerId& sender) = 0;
    virtual common::Result<void> handleChunk(const domain::FileChunk& chunk, const common::PeerId& sender) = 0;
    virtual void handleAck(const common::TransferId& transferId, uint32_t chunkIndex) = 0;
};

class TransferManager : public IFileTransferReceiver {
public:
    TransferManager(std::shared_ptr<IFileStorage> storage,
                    std::shared_ptr<IFileManager> fileManager,
                    std::shared_ptr<IChunker> chunker,
                    std::shared_ptr<networking::IFrameSender> frameSender,
                    std::shared_ptr<persistence::IFileTransferRepository> repo,
                    std::shared_ptr<runtime::TaskExecutor> executor,
                    uint32_t maxInFlightChunks = 50)
        : storage_(std::move(storage)),
          fileManager_(std::move(fileManager)),
          chunker_(std::move(chunker)),
          frameSender_(std::move(frameSender)),
          repo_(std::move(repo)),
          executor_(std::move(executor)),
          maxInFlightChunks_(maxInFlightChunks) {}

    common::Result<void> startSend(domain::FileTransfer transfer, std::string filePath) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            activeTransfers_[transfer.transferId] = std::make_shared<domain::FileTransfer>(transfer);
            filePaths_[transfer.transferId] = filePath;
        }

        repo_->save(transfer);

        // Send FILE_OFFER frame
        domain::FileOffer offer;
        offer.transferId = transfer.transferId;
        offer.fileName = transfer.fileName;
        offer.fileSize = transfer.fileSize;
        offer.totalChunks = transfer.totalChunks;
        offer.sha256 = transfer.sha256;

        networking::Frame offerFrame;
        offerFrame.header.type = common::MessageType::FileOffer;
        // In full pipeline, encoded via Protobuf
        return frameSender_->send(transfer.peerId, offerFrame);
    }

    common::Result<void> handleOffer(const domain::FileOffer& offer, const common::PeerId& sender) override {
        domain::FileTransfer transfer(
            offer.transferId, sender, offer.fileName, offer.fileSize,
            offer.totalChunks, offer.sha256, common::TransferDirection::Receive
        );
        
        {
            std::lock_guard<std::mutex> lock(mutex_);
            activeTransfers_[offer.transferId] = std::make_shared<domain::FileTransfer>(transfer);
        }
        repo_->save(transfer);
        return common::Result<void>::ok();
    }

    common::Result<void> handleChunk(const domain::FileChunk& chunk, const common::PeerId& sender) override {
        std::shared_ptr<domain::FileTransfer> transfer;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = activeTransfers_.find(chunk.transferId);
            if (it == activeTransfers_.end()) return common::Error(common::ErrorCode::NotFound, "Transfer not found");
            transfer = it->second;
        }

        transfer->markReceived(chunk.index);
        repo_->updateBitfield(transfer->transferId, transfer->chunkBitfield);

        // Send FILE_CHUNK_ACK
        networking::Frame ackFrame;
        ackFrame.header.type = common::MessageType::FileChunkAck;
        frameSender_->send(sender, ackFrame);

        if (transfer->isComplete()) {
            transfer->transition(common::TransferEvent::AllChunksDone);
            transfer->transition(common::TransferEvent::Verified);
            repo_->updateStatus(transfer->transferId, common::TransferStatus::Complete);
        }

        return common::Result<void>::ok();
    }

    void handleAck(const common::TransferId& transferId, uint32_t chunkIndex) override {
        std::shared_ptr<domain::FileTransfer> transfer;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            auto it = activeTransfers_.find(transferId);
            if (it == activeTransfers_.end()) return;
            transfer = it->second;
        }

        transfer->markReceived(chunkIndex);
        if (transfer->unackedChunks > 0) {
            transfer->unackedChunks--;
        }

        // Pump next chunks
        enqueueChunkTasks(*transfer);
    }

    void accept(const common::TransferId& transferId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = activeTransfers_.find(transferId);
        if (it != activeTransfers_.end()) {
            it->second->transition(common::TransferEvent::Start);
            repo_->updateStatus(transferId, common::TransferStatus::Active);
        }
    }

    void reject(const common::TransferId& transferId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = activeTransfers_.find(transferId);
        if (it != activeTransfers_.end()) {
            it->second->transition(common::TransferEvent::Cancel);
            repo_->updateStatus(transferId, common::TransferStatus::Aborted);
        }
    }

    void cancel(const common::TransferId& transferId) {
        reject(transferId);
    }

private:
    void enqueueChunkTasks(domain::FileTransfer& transfer) {
        while (transfer.unackedChunks < maxInFlightChunks_) {
            // Find next unreceived chunk
            uint32_t nextChunk = 0;
            bool found = false;
            for (uint32_t i = 0; i < transfer.totalChunks; ++i) {
                if (!transfer.isReceived(i)) {
                    nextChunk = i;
                    found = true;
                    break;
                }
            }
            if (!found) break;

            transfer.unackedChunks++;
            
            auto tid = transfer.transferId;
            auto pid = transfer.peerId;
            executor_->submit([this, tid, pid, nextChunk]() {
                networking::Frame chunkFrame;
                chunkFrame.header.type = common::MessageType::FileChunk;
                frameSender_->send(pid, chunkFrame);
            });
        }
    }

    std::shared_ptr<IFileStorage> storage_;
    std::shared_ptr<IFileManager> fileManager_;
    std::shared_ptr<IChunker> chunker_;
    std::shared_ptr<networking::IFrameSender> frameSender_;
    std::shared_ptr<persistence::IFileTransferRepository> repo_;
    std::shared_ptr<runtime::TaskExecutor> executor_;
    uint32_t maxInFlightChunks_;

    mutable std::mutex mutex_;
    std::unordered_map<common::TransferId, std::shared_ptr<domain::FileTransfer>> activeTransfers_;
    std::unordered_map<common::TransferId, std::string> filePaths_;
};

class IFileService {
public:
    virtual ~IFileService() = default;
    virtual common::Result<common::TransferId> sendFile(const common::PeerId& peerId, std::string_view path) = 0;
    virtual common::Result<void> acceptTransfer(const common::TransferId& id) = 0;
    virtual common::Result<void> rejectTransfer(const common::TransferId& id) = 0;
    virtual common::Result<void> cancel(const common::TransferId& id) = 0;
};

class FileService : public IFileService {
public:
    explicit FileService(std::shared_ptr<TransferManager> transferManager,
                         std::shared_ptr<IFileStorage> storage,
                         std::shared_ptr<IChunker> chunker)
        : transferManager_(std::move(transferManager)),
          storage_(std::move(storage)),
          chunker_(std::move(chunker)) {}

    common::Result<common::TransferId> sendFile(const common::PeerId& peerId, std::string_view path) override {
        auto readerRes = storage_->openRead(path);
        if (!readerRes.isOk()) return readerRes.error();

        auto& reader = readerRes.value();
        uint64_t fileSize = reader->size();
        uint32_t totalChunks = chunker_->chunkCount(fileSize);

        common::TransferId tid;
        // Random transfer UUID
        randombytes_buf(tid.rawData(), 16);

        std::string fileName = std::filesystem::path(path).filename().string();
        domain::FileTransfer transfer(tid, peerId, fileName, fileSize, totalChunks, "dummy_hash", common::TransferDirection::Send);

        auto startRes = transferManager_->startSend(transfer, std::string(path));
        if (!startRes.isOk()) return startRes.error();

        return tid;
    }

    common::Result<void> acceptTransfer(const common::TransferId& id) override {
        transferManager_->accept(id);
        return common::Result<void>::ok();
    }

    common::Result<void> rejectTransfer(const common::TransferId& id) override {
        transferManager_->reject(id);
        return common::Result<void>::ok();
    }

    common::Result<void> cancel(const common::TransferId& id) override {
        transferManager_->cancel(id);
        return common::Result<void>::ok();
    }

private:
    std::shared_ptr<TransferManager> transferManager_;
    std::shared_ptr<IFileStorage> storage_;
    std::shared_ptr<IChunker> chunker_;
};

} // namespace p2p::application
