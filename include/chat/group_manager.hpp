#pragma once

// ============================================================
// chat/group_manager.hpp
// Group chat: creation, membership, key distribution,
// message routing to all members.
// ============================================================

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>

#include <spdlog/spdlog.h>
#include <spdlog/fmt/ostr.h>

#include "common/types.hpp"
#include "crypto/crypto_manager.hpp"
#include "storage/database.hpp"

namespace p2p::transport { class ConnectionManager; }

namespace p2p::chat {

struct GroupInfo {
    std::string          group_id;    // UUID v4
    std::string          name;
    std::vector<NodeId>  members;
    NodeId               admin;
    crypto::AesKey       group_key;   // symmetric group key
    bool                 is_local_admin{false};
    TimePoint            created_at{};
};

class GroupManager {
public:
    GroupManager(boost::asio::io_context&      ioc,
                 transport::ConnectionManager& conns,
                 crypto::CryptoManager&        crypto,
                 storage::Database&            db,
                 const NodeId&                 self_id,
                 const crypto::IdentityKeyPair& local_keys,
                 std::shared_ptr<spdlog::logger> logger);

    // ── Lifecycle ─────────────────────────────────────────────
    void load_from_db();

    // ── Group CRUD ────────────────────────────────────────────
    boost::asio::awaitable<GroupInfo> create_group(
        std::string name,
        std::vector<NodeId> members);

    boost::asio::awaitable<void> add_member(
        const std::string& group_id,
        const NodeId& new_member,
        const crypto::Ed25519PubKey& member_pk);

    boost::asio::awaitable<void> remove_member(
        const std::string& group_id,
        const NodeId& member);

    boost::asio::awaitable<void> dissolve_group(const std::string& group_id);

    // ── Key rotation ─────────────────────────────────────────
    boost::asio::awaitable<void> rotate_key(const std::string& group_id);

    // ── Lookup ────────────────────────────────────────────────
    [[nodiscard]] std::optional<GroupInfo> find(const std::string& group_id) const;
    [[nodiscard]] std::vector<GroupInfo>   all_groups() const;
    [[nodiscard]] bool is_member(const std::string& group_id,
                                  const NodeId& node) const;

    // ── Receive group membership events ──────────────────────
    void handle_membership_update(const NodeId& from,
                                  const std::string& group_id,
                                  uint8_t event_type,
                                  const NodeId& affected_id,
                                  ByteSpan encrypted_key,
                                  ByteSpan nonce);

    // ── Get group key (for encryption/decryption) ─────────────
    [[nodiscard]] std::optional<crypto::AesKey> get_group_key(
        const std::string& group_id) const;

private:
    // Send a group membership update to a specific member
    boost::asio::awaitable<void> send_membership_update(
        const NodeId& to,
        const crypto::Ed25519PubKey& to_pk,
        const GroupInfo& group,
        uint8_t event_type,
        const NodeId& affected_id);

    boost::asio::io_context&        ioc_;
    transport::ConnectionManager&   conns_;
    crypto::CryptoManager&          crypto_;
    storage::Database&              db_;
    NodeId                          self_id_;
    crypto::IdentityKeyPair         local_keys_;
    std::shared_ptr<spdlog::logger> logger_;

    mutable std::mutex                           groups_mutex_;
    std::unordered_map<std::string, GroupInfo>   groups_;
};

} // namespace p2p::chat
