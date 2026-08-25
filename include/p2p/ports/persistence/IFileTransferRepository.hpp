#pragma once

// include/p2p/ports/persistence/IFileTransferRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/domain/file_transfer/ChunkBitfield.hpp"
#include "p2p/domain/file_transfer/FileTransfer.hpp"
#include "p2p/domain/file_transfer/TransferStatus.hpp"

#include <vector>

namespace p2p {

class IFileTransferRepository {
public:
    virtual ~IFileTransferRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>                     save(const FileTransfer& rec) = 0;
    [[nodiscard]] virtual Result<FileTransfer>             getById(const TransferId& id) = 0;
    [[nodiscard]] virtual Result<void>                     updateBitfield(const TransferId& id, const ChunkBitfield& bitfield) = 0;
    [[nodiscard]] virtual Result<void>                     updateStatus(const TransferId& id, TransferStatus status) = 0;
    [[nodiscard]] virtual Result<std::vector<FileTransfer>> listIncomplete() = 0;
};

}  // namespace p2p
