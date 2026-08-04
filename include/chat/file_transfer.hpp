#pragma once

// ============================================================
// chat/file_transfer.hpp
// Chunked, encrypted, resumable file transfer.
//
// - Files are split into CHUNK_SIZE (64 KB) chunks
// - Each chunk is encrypted with a per-file AES-256-GCM key
// - The file key is encrypted to the recipient's X25519 pubkey
// - SHA-256 hash of each chunk + full file verified on receipt
// - Resume: receiver tracks which chunks arrived (bitmask)
// - Parallel chunks: up to max_parallel_chunks in-flight
// ============================================================

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/steady_timer.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/types.hpp"
#include "common/config.hpp"
#include "crypto/crypto_manager.hpp"

namespace p2p::transport { class ConnectionManager; }
namespace p2p::storage    { class Database; }

namespace p2p::chat {

// ── Transfer state ────────────────────────────────────────────
enum class TransferState : uint8_t {
    Init        = 0,
    InProgress  = 1,
    Paused      = 2,
    Completed   = 3,
    Failed      = 4,
    Cancelled   = 5
};

// ── Inbound transfer context ──────────────────────────────────
struct InboundTransfer {
    std::string    transfer_id;
    NodeId         sender_id;
    std::string    filename;
    uint64_t       total_size{0};
    uint32_t       total_chunks{0};
    uint32_t       chunk_size{0};
    Bytes          sha256_hash;
    std::string    local_path;
    crypto::AesKey file_key;
    Bytes          file_nonce;
    std::vector<bool> received_chunks;
    TransferState  state{TransferState::Init};
    TimePoint      started_at{};
};

// ── Outbound transfer context ─────────────────────────────────
struct OutboundTransfer {
    std::string    transfer_id;
    NodeId         recipient_id;
    std::string    source_path;
    uint64_t       total_size{0};
    uint32_t       total_chunks{0};
    uint32_t       chunk_size{0};
    Bytes          sha256_hash;
    crypto::AesKey file_key;
    Bytes          file_nonce;
    std::atomic<uint32_t> chunks_acked{0};
    TransferState  state{TransferState::Init};
    TimePoint      started_at{};
};

// ── Progress callback ─────────────────────────────────────────
using ProgressCallback = std::function<void(
    const std::string& transfer_id,
    uint32_t           chunks_done,
    uint32_t           total_chunks,
    TransferState      state)>;

class FileTransferManager {
public:
    FileTransferManager(boost::asio::io_context&      ioc,
                        transport::ConnectionManager& conns,
                        crypto::CryptoManager&        crypto,
                        storage::Database&            db,
                        const Config&                 cfg,
                        const crypto::IdentityKeyPair& local_keys,
                        std::shared_ptr<spdlog::logger> logger);
    ~FileTransferManager();

    // ── Send a file ───────────────────────────────────────────
    boost::asio::awaitable<std::string> send_file(
        const NodeId&                recipient,
        const crypto::Ed25519PubKey& recipient_pk,
        const std::string&           file_path);

    // ── Cancel a transfer ─────────────────────────────────────
    void cancel(const std::string& transfer_id);
    void pause (const std::string& transfer_id);
    void resume(const std::string& transfer_id);

    // ── Receive events (called by MessageRouter) ──────────────
    boost::asio::awaitable<void> handle_transfer_request(
        const NodeId& from,
        const std::string& transfer_id,
        const std::string& filename,
        uint64_t total_size,
        uint32_t total_chunks,
        uint32_t chunk_size,
        const Bytes& sha256_hash,
        const std::string& mime_type,
        const Bytes& encrypted_file_key,
        const Bytes& file_nonce,
        const crypto::Ed25519PubKey& sender_pk);

    boost::asio::awaitable<void> handle_chunk(
        const NodeId& from,
        const std::string& transfer_id,
        uint32_t chunk_index,
        const Bytes& data,
        const Bytes& chunk_hash,
        bool is_last);

    void handle_ack(const NodeId& from,
                    const std::string& transfer_id,
                    uint32_t chunk_index,
                    bool ok);

    // ── Progress callback ─────────────────────────────────────
    void on_progress(ProgressCallback cb) { progress_cb_ = std::move(cb); }

    // ── Status ────────────────────────────────────────────────
    [[nodiscard]] std::optional<TransferState> transfer_state(
        const std::string& transfer_id) const;

private:
    boost::asio::awaitable<void> do_send(
        std::shared_ptr<OutboundTransfer> tx,
        const crypto::Ed25519PubKey& recipient_pk);

    boost::asio::awaitable<void> finalize_inbound(
        std::shared_ptr<InboundTransfer> rx);

    Bytes hash_file(const std::string& path) const;
    Bytes hash_chunk(ByteSpan data) const;

    boost::asio::io_context&        ioc_;
    transport::ConnectionManager&   conns_;
    crypto::CryptoManager&          crypto_;
    storage::Database&              db_;
    const Config&                   cfg_;
    crypto::IdentityKeyPair         local_keys_;
    std::shared_ptr<spdlog::logger> logger_;

    mutable std::mutex                               transfers_mutex_;
    std::unordered_map<std::string,
        std::shared_ptr<OutboundTransfer>>           outbound_;
    std::unordered_map<std::string,
        std::shared_ptr<InboundTransfer>>            inbound_;

    ProgressCallback                                 progress_cb_;
};

} // namespace p2p::chat
