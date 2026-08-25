#pragma once

// src/p2p/infrastructure/persistence/SqliteFileTransferRepository.hpp

#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/ports/persistence/IFileTransferRepository.hpp"

#include <memory>

namespace p2p {

class SqliteFileTransferRepository : public IFileTransferRepository {
public:
    explicit SqliteFileTransferRepository(std::shared_ptr<DatabaseConnectionPool> pool) noexcept
        : pool_{std::move(pool)} {}

    [[nodiscard]] Result<void>                     save(const FileTransfer& rec) override;
    [[nodiscard]] Result<FileTransfer>             getById(const TransferId& id) override;
    [[nodiscard]] Result<void>                     updateBitfield(const TransferId& id, const ChunkBitfield& bitfield) override;
    [[nodiscard]] Result<void>                     updateStatus(const TransferId& id, TransferStatus status) override;
    [[nodiscard]] Result<std::vector<FileTransfer>> listIncomplete() override;

private:
    std::shared_ptr<DatabaseConnectionPool> pool_;
};

}  // namespace p2p
