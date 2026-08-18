#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/common/utilities/ChunkBitfield.hpp"
#include <string>
#include <vector>
#include <mutex>
#include <map>

namespace p2p::domain {

struct FileOffer {
    common::TransferId transferId{};
    std::string fileName;
    uint64_t fileSize{0};
    uint32_t totalChunks{0};
    std::string sha256;
};

struct FileChunk {
    common::TransferId transferId{};
    uint32_t index{0};
    std::vector<uint8_t> data;
    std::string sha256;
};

class FileTransferStateMachine {
public:
    FileTransferStateMachine() : current_(common::TransferStatus::Pending) {}

    common::Result<void> transition(common::TransferEvent event) {
        switch (current_) {
            case common::TransferStatus::Pending:
                if (event == common::TransferEvent::Start) {
                    current_ = common::TransferStatus::Active;
                    return common::Result<void>::ok();
                } else if (event == common::TransferEvent::Cancel) {
                    current_ = common::TransferStatus::Aborted;
                    return common::Result<void>::ok();
                }
                break;
            case common::TransferStatus::Active:
                if (event == common::TransferEvent::Pause) {
                    current_ = common::TransferStatus::Paused;
                    return common::Result<void>::ok();
                } else if (event == common::TransferEvent::AllChunksDone) {
                    current_ = common::TransferStatus::Verifying;
                    return common::Result<void>::ok();
                } else if (event == common::TransferEvent::Cancel) {
                    current_ = common::TransferStatus::Aborted;
                    return common::Result<void>::ok();
                } else if (event == common::TransferEvent::ErrorOccurred) {
                    current_ = common::TransferStatus::Failed;
                    return common::Result<void>::ok();
                }
                break;
            case common::TransferStatus::Paused:
                if (event == common::TransferEvent::Resume) {
                    current_ = common::TransferStatus::Active;
                    return common::Result<void>::ok();
                } else if (event == common::TransferEvent::Cancel) {
                    current_ = common::TransferStatus::Aborted;
                    return common::Result<void>::ok();
                }
                break;
            case common::TransferStatus::Verifying:
                if (event == common::TransferEvent::Verified) {
                    current_ = common::TransferStatus::Complete;
                    return common::Result<void>::ok();
                } else if (event == common::TransferEvent::VerifyFailed || event == common::TransferEvent::ErrorOccurred) {
                    current_ = common::TransferStatus::Failed;
                    return common::Result<void>::ok();
                }
                break;
            case common::TransferStatus::Complete:
            case common::TransferStatus::Failed:
            case common::TransferStatus::Aborted:
                return common::Error(common::ErrorCode::StateTransitionInvalid, "Terminal transfer state");
        }
        return common::Error(common::ErrorCode::StateTransitionInvalid, "Invalid transfer state transition");
    }

    [[nodiscard]] common::TransferStatus state() const noexcept { return current_; }
    [[nodiscard]] bool isTerminal() const noexcept {
        return current_ == common::TransferStatus::Complete ||
               current_ == common::TransferStatus::Failed ||
               current_ == common::TransferStatus::Aborted;
    }

private:
    common::TransferStatus current_;
};

class FileTransfer {
public:
    common::TransferId transferId{};
    common::PeerId peerId{};
    std::string fileName;
    uint64_t fileSize{0};
    uint32_t totalChunks{0};
    common::ChunkBitfield chunkBitfield{};
    uint32_t unackedChunks{0};
    std::string sha256;
    common::TransferDirection direction{common::TransferDirection::Send};

    FileTransfer() = default;
    
    FileTransfer(const common::TransferId& tid, const common::PeerId& pid,
                 std::string name, uint64_t size, uint32_t chunks,
                 std::string hash, common::TransferDirection dir)
        : transferId(tid), peerId(pid), fileName(std::move(name)),
          fileSize(size), totalChunks(chunks), chunkBitfield(chunks),
          unackedChunks(0), sha256(std::move(hash)), direction(dir) {}

    [[nodiscard]] common::TransferStatus status() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return stateMachine_.state();
    }

    common::Result<void> transition(common::TransferEvent event) {
        std::lock_guard<std::mutex> lock(mutex_);
        return stateMachine_.transition(event);
    }

    [[nodiscard]] bool isComplete() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return chunkBitfield.isComplete();
    }

    void markReceived(uint32_t index) {
        std::lock_guard<std::mutex> lock(mutex_);
        chunkBitfield.markReceived(index);
    }

    [[nodiscard]] bool isReceived(uint32_t index) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return chunkBitfield.isReceived(index);
    }

private:
    mutable std::mutex mutex_;
    FileTransferStateMachine stateMachine_{};
};

} // namespace p2p::domain
