#pragma once

// include/p2p/domain/file_transfer/IFileService.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/domain/file_transfer/FileChunk.hpp"
#include "p2p/domain/file_transfer/FileOffer.hpp"

#include <string>

namespace p2p {

class IFileService {
public:
    virtual ~IFileService() noexcept = default;

    [[nodiscard]] virtual Result<TransferId> sendFile(const PeerId& peerId, std::string path) = 0;
    [[nodiscard]] virtual Result<void>       acceptTransfer(const TransferId& id) = 0;
    [[nodiscard]] virtual Result<void>       rejectTransfer(const TransferId& id) = 0;
    [[nodiscard]] virtual Result<void>       cancel(const TransferId& id) = 0;
    [[nodiscard]] virtual Result<void>       resume(const TransferId& id) = 0;
};

class IFileTransferReceiver {
public:
    virtual ~IFileTransferReceiver() noexcept = default;

    [[nodiscard]] virtual Result<void> handleOffer(const PeerId& sender, const FileOffer& offer) = 0;
    [[nodiscard]] virtual Result<void> handleChunk(const PeerId& sender, const FileChunk& chunk) = 0;
    virtual void                       handleAck(const PeerId& sender, const TransferId& transferId, std::uint32_t chunkIndex) = 0;
};

}  // namespace p2p
