// src/p2p/infrastructure/persistence/SqliteFileTransferRepository.cpp

#include "p2p/infrastructure/persistence/SqliteFileTransferRepository.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

namespace {

FileTransfer parseTransferRow(sqlite3_stmt* raw) {
    const auto* tIdBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
    TransferId tId;
    std::copy_n(tIdBlob, 16, tId.value.begin());

    const auto* pIdBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 1));
    PeerId pId;
    std::copy_n(pIdBlob, 20, pId.value.begin());

    const auto* fnText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 2));
    std::string fileName = fnText ? fnText : "";

    std::uint64_t fileSize = static_cast<std::uint64_t>(sqlite3_column_int64(raw, 3));
    std::uint32_t totalChunks = static_cast<std::uint32_t>(sqlite3_column_int(raw, 4));

    const auto* bfBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 5));
    int bfBytes = sqlite3_column_bytes(raw, 5);

    const auto* shaText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 6));
    std::string sha256 = shaText ? shaText : "";

    auto direction = static_cast<TransferDirection>(sqlite3_column_int(raw, 7));
    auto status = static_cast<TransferStatus>(sqlite3_column_int(raw, 8));

    FileTransfer transfer{tId, pId, fileName, fileSize, totalChunks, sha256, direction, status};
    if (bfBlob && bfBytes > 0) {
        ChunkBitfield bf;
        bf.deserialize(std::span<const std::byte>(bfBlob, static_cast<std::size_t>(bfBytes)), totalChunks);
        transfer.setBitfield(std::move(bf));
    }

    return transfer;
}

}  // namespace

Result<void> SqliteFileTransferRepository::save(const FileTransfer& rec) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO file_transfers "
        "(transfer_id, peer_id, file_name, file_size, total_chunks, chunk_bitfield, sha256, direction, status) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, rec.transferId().value.data(), rec.transferId().value.size());
    (void)stmt.bindBlob(2, rec.peerId().value.data(), rec.peerId().value.size());
    (void)stmt.bindText(3, rec.fileName());
    (void)stmt.bindInt64(4, static_cast<std::int64_t>(rec.fileSize()));
    (void)stmt.bindInt(5, static_cast<int>(rec.totalChunks()));

    auto bfData = rec.chunkBitfield().serialize();
    (void)stmt.bindBlob(6, bfData.data(), bfData.size());
    (void)stmt.bindText(7, rec.sha256());
    (void)stmt.bindInt(8, static_cast<int>(rec.direction()));
    (void)stmt.bindInt(9, static_cast<int>(rec.status()));

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<FileTransfer> SqliteFileTransferRepository::getById(const TransferId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT transfer_id, peer_id, file_name, file_size, total_chunks, chunk_bitfield, sha256, direction, status "
        "FROM file_transfers WHERE transfer_id = ?;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, id.value.data(), id.value.size());
    auto stepRes = stmtRes->step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "File transfer not found"));
    }

    FileTransfer ft = parseTransferRow(stmtRes->get());
    pool_->release(std::move(conn));
    return ft;
}

Result<void> SqliteFileTransferRepository::updateBitfield(const TransferId& id, const ChunkBitfield& bitfield) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("UPDATE file_transfers SET chunk_bitfield = ? WHERE transfer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto bfData = bitfield.serialize();
    (void)stmtRes->bindBlob(1, bfData.data(), bfData.size());
    (void)stmtRes->bindBlob(2, id.value.data(), id.value.size());

    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<void> SqliteFileTransferRepository::updateStatus(const TransferId& id, TransferStatus status) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("UPDATE file_transfers SET status = ? WHERE transfer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt(1, static_cast<int>(status));
    (void)stmtRes->bindBlob(2, id.value.data(), id.value.size());

    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<std::vector<FileTransfer>> SqliteFileTransferRepository::listIncomplete() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT transfer_id, peer_id, file_name, file_size, total_chunks, chunk_bitfield, sha256, direction, status "
        "FROM file_transfers WHERE status IN (0, 1, 2, 3);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    std::vector<FileTransfer> list;
    auto& stmt = *stmtRes;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;
        list.push_back(parseTransferRow(stmt.get()));
    }

    pool_->release(std::move(conn));
    return list;
}

}  // namespace p2p
