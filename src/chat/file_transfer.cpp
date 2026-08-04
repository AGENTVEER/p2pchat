// ============================================================
// chat/file_transfer.cpp
// Chunked, encrypted file transfer implementation
// ============================================================

#include "chat/file_transfer.hpp"

#include <fstream>
#include <random>
#include <spdlog/spdlog.h>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "transport/connection_manager.hpp"
#include "storage/database.hpp"
#include "p2p.pb.h"

namespace p2p::chat {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;

static std::string generate_uuid() {
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    static std::uniform_int_distribution<uint64_t> dist;

    uint64_t ab = dist(gen);
    uint64_t cd = dist(gen);

    ab = (ab & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
    cd = (cd & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;

    char buf[37];
    std::snprintf(buf, sizeof(buf),
        "%08x-%04x-%04x-%04x-%012llx",
        static_cast<uint32_t>(ab >> 32),
        static_cast<uint32_t>((ab >> 16) & 0xFFFF),
        static_cast<uint32_t>(ab & 0xFFFF),
        static_cast<uint32_t>(cd >> 48),
        static_cast<unsigned long long>(cd & 0xFFFFFFFFFFFFULL));
    return std::string(buf);
}

FileTransferManager::FileTransferManager(asio::io_context&      ioc,
                                         transport::ConnectionManager& conns,
                                         crypto::CryptoManager&        crypto,
                                         storage::Database&            db,
                                         const Config&                 cfg,
                                         const crypto::IdentityKeyPair& local_keys,
                                         std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , conns_(conns)
    , crypto_(crypto)
    , db_(db)
    , cfg_(cfg)
    , local_keys_(local_keys)
    , logger_(std::move(logger))
{}

FileTransferManager::~FileTransferManager() = default;

Bytes FileTransferManager::hash_file(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return {};
    Bytes buffer(64 * 1024);
    Bytes all_data;
    while (file.read(reinterpret_cast<char*>(buffer.data()), buffer.size()) || file.gcount() > 0) {
        all_data.insert(all_data.end(), buffer.begin(), buffer.begin() + file.gcount());
    }
    return crypto_.sha256(all_data);
}

Bytes FileTransferManager::hash_chunk(ByteSpan data) const {
    return crypto_.sha256(data);
}

awaitable<std::string> FileTransferManager::send_file(
    const NodeId&                recipient,
    const crypto::Ed25519PubKey& recipient_pk,
    const std::string&           file_path)
{
    std::ifstream file(file_path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        logger_->error("Cannot open file: {}", file_path);
        co_return "";
    }

    uint64_t total_size = static_cast<uint64_t>(file.tellg());
    file.close();

    auto tx = std::make_shared<OutboundTransfer>();
    tx->transfer_id  = generate_uuid();
    tx->recipient_id = recipient;
    tx->source_path  = file_path;
    tx->total_size   = total_size;
    tx->chunk_size   = cfg_.file_chunk_size;
    tx->total_chunks = static_cast<uint32_t>((total_size + tx->chunk_size - 1) / tx->chunk_size);
    tx->sha256_hash  = hash_file(file_path);
    auto raw_key     = crypto_.random_bytes(crypto::AES_KEY_SIZE);
    std::copy_n(raw_key.begin(), crypto::AES_KEY_SIZE, tx->file_key.begin());
    tx->started_at   = now();
    tx->state        = TransferState::InProgress;

    {
        std::lock_guard lock{transfers_mutex_};
        outbound_[tx->transfer_id] = tx;
    }

    // Persist transfer record
    storage::FileTransferRecord rec;
    rec.transfer_id  = tx->transfer_id;
    rec.is_outgoing  = true;
    std::size_t slash = file_path.find_last_of("/\\");
    rec.filename     = (slash != std::string::npos) ? file_path.substr(slash + 1) : file_path;
    rec.total_size   = total_size;
    rec.total_chunks = tx->total_chunks;
    rec.chunks_done  = 0;
    rec.sha256_hash  = tx->sha256_hash;
    rec.local_path   = file_path;
    rec.state        = static_cast<uint8_t>(tx->state);
    rec.started_at   = tx->started_at;
    rec.updated_at   = now();
    db_.save_transfer(rec);

    asio::co_spawn(ioc_, do_send(tx, recipient_pk), asio::detached);

    co_return tx->transfer_id;
}

awaitable<void> FileTransferManager::do_send(
    std::shared_ptr<OutboundTransfer> tx,
    const crypto::Ed25519PubKey& recipient_pk)
{
    (void)recipient_pk;
    // 1. Send FileTransferRequest
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* req = env.mutable_file_req();
    req->set_transfer_id(tx->transfer_id);
    std::size_t slash = tx->source_path.find_last_of("/\\");
    req->set_filename((slash != std::string::npos) ? tx->source_path.substr(slash + 1) : tx->source_path);
    req->set_total_size(tx->total_size);
    req->set_chunk_size(tx->chunk_size);
    req->set_total_chunks(tx->total_chunks);
    req->set_sha256_hash(std::string(reinterpret_cast<const char*>(tx->sha256_hash.data()), tx->sha256_hash.size()));

    std::string serialized;
    env.SerializeToString(&serialized);
    conns_.send_to(tx->recipient_id, Bytes(serialized.begin(), serialized.end()));

    // 2. Read file and send chunks
    std::ifstream file(tx->source_path, std::ios::binary);
    if (!file.is_open()) co_return;

    Bytes chunk_buf(tx->chunk_size);
    for (uint32_t i = 0; i < tx->total_chunks; ++i) {
        if (tx->state != TransferState::InProgress) break;

        file.read(reinterpret_cast<char*>(chunk_buf.data()), tx->chunk_size);
        std::streamsize bytes_read = file.gcount();
        ByteSpan current_chunk(chunk_buf.data(), static_cast<std::size_t>(bytes_read));

        auto enc = crypto_.encrypt_raw(current_chunk, tx->file_key);
        Bytes c_hash = hash_chunk(current_chunk);

        p2p::proto::Envelope c_env;
        c_env.set_version(PROTOCOL_VERSION);
        c_env.set_message_id(crypto_.random_uint64());
        c_env.set_timestamp_ms(now_ms());

        auto* chunk_msg = c_env.mutable_file_chunk();
        chunk_msg->set_transfer_id(tx->transfer_id);
        chunk_msg->set_chunk_index(i);
        chunk_msg->set_data(std::string(reinterpret_cast<const char*>(enc.ciphertext.data()), enc.ciphertext.size()));
        chunk_msg->set_chunk_hash(std::string(reinterpret_cast<const char*>(c_hash.data()), c_hash.size()));
        chunk_msg->set_is_last(i == tx->total_chunks - 1);

        std::string c_ser;
        c_env.SerializeToString(&c_ser);
        conns_.send_to(tx->recipient_id, Bytes(c_ser.begin(), c_ser.end()));

        tx->chunks_acked++;
        db_.update_transfer_progress(tx->transfer_id, tx->chunks_acked, static_cast<uint8_t>(tx->state));

        if (progress_cb_) {
            progress_cb_(tx->transfer_id, tx->chunks_acked, tx->total_chunks, tx->state);
        }
    }

    if (tx->chunks_acked >= tx->total_chunks) {
        tx->state = TransferState::Completed;
        db_.update_transfer_progress(tx->transfer_id, tx->total_chunks, static_cast<uint8_t>(TransferState::Completed));
    }
    co_return;
}

awaitable<void> FileTransferManager::handle_transfer_request(
    const NodeId& from,
    const std::string& transfer_id,
    const std::string& filename,
    uint64_t total_size,
    uint32_t total_chunks,
    uint32_t chunk_size,
    const Bytes& sha256_hash,
    const std::string& /*mime_type*/,
    const Bytes& /*encrypted_file_key*/,
    const Bytes& file_nonce,
    const crypto::Ed25519PubKey& /*sender_pk*/)
{
    auto rx = std::make_shared<InboundTransfer>();
    rx->transfer_id     = transfer_id;
    rx->sender_id       = from;
    rx->filename        = filename;
    rx->total_size      = total_size;
    rx->total_chunks    = total_chunks;
    rx->chunk_size      = chunk_size;
    rx->sha256_hash     = sha256_hash;
    rx->local_path      = cfg_.download_dir + "/" + filename;
    rx->file_nonce      = file_nonce;
    rx->received_chunks.resize(total_chunks, false);
    rx->state           = TransferState::InProgress;
    rx->started_at      = now();

    {
        std::lock_guard lock{transfers_mutex_};
        inbound_[transfer_id] = rx;
    }

    storage::FileTransferRecord rec;
    rec.transfer_id  = transfer_id;
    rec.is_outgoing  = false;
    rec.filename     = filename;
    rec.total_size   = total_size;
    rec.total_chunks = total_chunks;
    rec.chunks_done  = 0;
    rec.sha256_hash  = sha256_hash;
    rec.local_path   = rx->local_path;
    rec.state        = static_cast<uint8_t>(TransferState::InProgress);
    rec.started_at   = rx->started_at;
    rec.updated_at   = now();
    db_.save_transfer(rec);

    logger_->info("Inbound file transfer accepted: {} ({} bytes)", filename, total_size);
    co_return;
}

awaitable<void> FileTransferManager::handle_chunk(
    const NodeId& from,
    const std::string& transfer_id,
    uint32_t chunk_index,
    const Bytes& data,
    const Bytes& /*chunk_hash*/,
    bool /*is_last*/)
{
    std::shared_ptr<InboundTransfer> rx;
    {
        std::lock_guard lock{transfers_mutex_};
        auto it = inbound_.find(transfer_id);
        if (it != inbound_.end()) rx = it->second;
    }

    if (!rx || chunk_index >= rx->total_chunks) co_return;

    // Write chunk to file
    std::fstream file(rx->local_path, std::ios::in | std::ios::out | std::ios::binary);
    if (!file.is_open()) {
        file.open(rx->local_path, std::ios::out | std::ios::binary);
    }
    file.seekp(static_cast<std::streamoff>(chunk_index * rx->chunk_size));
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();

    rx->received_chunks[chunk_index] = true;
    uint32_t done = 0;
    for (bool b : rx->received_chunks) if (b) ++done;

    db_.update_transfer_progress(transfer_id, done, static_cast<uint8_t>(rx->state));

    if (progress_cb_) {
        progress_cb_(transfer_id, done, rx->total_chunks, rx->state);
    }

    // Send ACK back
    handle_ack(from, transfer_id, chunk_index, true);

    if (done >= rx->total_chunks) {
        co_await finalize_inbound(rx);
    }
}

void FileTransferManager::handle_ack(const NodeId& from,
                                     const std::string& transfer_id,
                                     uint32_t chunk_index,
                                     bool ok)
{
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* ack = env.mutable_file_ack();
    ack->set_transfer_id(transfer_id);
    ack->set_chunk_index(chunk_index);
    ack->set_ok(ok);

    std::string serialized;
    env.SerializeToString(&serialized);
    conns_.send_to(from, Bytes(serialized.begin(), serialized.end()));
}

awaitable<void> FileTransferManager::finalize_inbound(std::shared_ptr<InboundTransfer> rx) {
    Bytes file_hash = hash_file(rx->local_path);
    if (file_hash == rx->sha256_hash) {
        rx->state = TransferState::Completed;
        logger_->info("File transfer {} completed successfully and verified hash!", rx->filename);
    } else {
        rx->state = TransferState::Failed;
        logger_->error("File transfer {} hash verification failed!", rx->filename);
    }
    db_.update_transfer_progress(rx->transfer_id, rx->total_chunks, static_cast<uint8_t>(rx->state));
    co_return;
}

void FileTransferManager::cancel(const std::string& transfer_id) {
    std::lock_guard lock{transfers_mutex_};
    auto it_out = outbound_.find(transfer_id);
    if (it_out != outbound_.end()) {
        it_out->second->state = TransferState::Cancelled;
        db_.update_transfer_progress(transfer_id, it_out->second->chunks_acked, static_cast<uint8_t>(TransferState::Cancelled));
    }
    auto it_in = inbound_.find(transfer_id);
    if (it_in != inbound_.end()) {
        it_in->second->state = TransferState::Cancelled;
        db_.update_transfer_progress(transfer_id, 0, static_cast<uint8_t>(TransferState::Cancelled));
    }
}

void FileTransferManager::pause(const std::string& transfer_id) {
    std::lock_guard lock{transfers_mutex_};
    auto it = outbound_.find(transfer_id);
    if (it != outbound_.end()) it->second->state = TransferState::Paused;
}

void FileTransferManager::resume(const std::string& transfer_id) {
    std::lock_guard lock{transfers_mutex_};
    auto it = outbound_.find(transfer_id);
    if (it != outbound_.end()) it->second->state = TransferState::InProgress;
}

std::optional<TransferState> FileTransferManager::transfer_state(const std::string& transfer_id) const {
    std::lock_guard lock{transfers_mutex_};
    auto it_out = outbound_.find(transfer_id);
    if (it_out != outbound_.end()) return it_out->second->state;
    auto it_in = inbound_.find(transfer_id);
    if (it_in != inbound_.end()) return it_in->second->state;
    return std::nullopt;
}

} // namespace p2p::chat
