#pragma once

// ============================================================
// chat/p2p_node.hpp
// Top-level application node — orchestrates all subsystems:
//   - IoContextPool
//   - CryptoManager
//   - Database
//   - NatTraversal
//   - ConnectionManager
//   - DhtNode
//   - MessageRouter
//   - GroupManager
//   - FileTransferManager
//   - Presence
// ============================================================

#include <memory>
#include <string>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/config.hpp"
#include "common/types.hpp"
#include "chat/message_router.hpp"
#include "chat/file_transfer.hpp"
#include "crypto/crypto_manager.hpp"

// Forward declarations to keep header light
namespace p2p::network  { class IoContextPool; }
namespace p2p::storage  { class Database; }
namespace p2p::nat      { class NatTraversal; }
namespace p2p::transport { class ConnectionManager; }
namespace p2p::dht      { class DhtNode; }
namespace p2p::chat     {
    class MessageRouter;
    class GroupManager;
    class FileTransferManager;
}

namespace p2p {

class P2PNode {
public:
    explicit P2PNode(const Config& cfg);
    ~P2PNode();

    // Non-copyable
    P2PNode(const P2PNode&)            = delete;
    P2PNode& operator=(const P2PNode&) = delete;

    // ── Lifecycle ─────────────────────────────────────────────
    // Initialize identity (load from DB or generate new)
    void init();

    // Start networking: bind sockets, gather NAT candidates,
    // connect to bootstrap nodes, join DHT.
    // Blocks until ready.
    void start();

    // Graceful shutdown
    void stop();

    // ── Chat API ─────────────────────────────────────────────

    // Send a private message; returns message_id
    std::string send_message(const std::string& recipient_hex_id,
                             const std::string& text);

    // Create a group; returns group_id
    std::string create_group(const std::string& name,
                             const std::vector<std::string>& member_hex_ids);

    // Send to group; returns message_id
    std::string send_group_message(const std::string& group_id,
                                   const std::string& text);

    // Send a file
    std::string send_file(const std::string& recipient_hex_id,
                          const std::string& file_path);

    // ── Accessors ─────────────────────────────────────────────
    [[nodiscard]] const NodeId& self_id() const noexcept;
    [[nodiscard]] std::string   self_id_hex() const;
    [[nodiscard]] std::string   alias()    const noexcept;

    // ── Callbacks (set before start()) ───────────────────────
    void on_message_received(chat::OnPrivateMessage cb);
    void on_group_message_received(chat::OnGroupMessage cb);
    void on_file_progress(chat::ProgressCallback cb);
    void on_presence_update(chat::OnPresenceUpdate cb);
    void on_delivery_status(chat::OnDeliveryStatus cb);

private:
    Config                                      cfg_;
    NodeId                                      self_id_{};
    std::string                                 alias_;

    // Crypto
    std::unique_ptr<crypto::CryptoManager>      crypto_;
    crypto::IdentityKeyPair                     identity_;

    // Infrastructure
    std::unique_ptr<network::IoContextPool>     io_pool_;
    std::unique_ptr<storage::Database>          db_;
    std::unique_ptr<nat::NatTraversal>          nat_;
    std::unique_ptr<transport::ConnectionManager> conns_;
    std::unique_ptr<dht::DhtNode>               dht_;

    // Chat
    std::unique_ptr<chat::MessageRouter>        router_;
    std::unique_ptr<chat::GroupManager>         groups_;
    std::unique_ptr<chat::FileTransferManager>  files_;

    // Registered callbacks
    chat::OnPrivateMessage   on_msg_cb_;
    chat::OnGroupMessage     on_group_msg_cb_;
    chat::ProgressCallback   on_file_cb_;
    chat::OnPresenceUpdate   on_presence_cb_;
    chat::OnDeliveryStatus   on_delivery_cb_;

    std::shared_ptr<spdlog::logger> logger_;
};

} // namespace p2p
