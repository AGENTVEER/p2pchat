// ============================================================
// chat/group_manager.cpp
// Group creation, membership events, key rotation
// ============================================================

#include "chat/group_manager.hpp"

#include <random>
#include <spdlog/spdlog.h>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "transport/connection_manager.hpp"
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

GroupManager::GroupManager(asio::io_context&      ioc,
                           transport::ConnectionManager& conns,
                           crypto::CryptoManager&        crypto,
                           storage::Database&            db,
                           const NodeId&                 self_id,
                           const crypto::IdentityKeyPair& local_keys,
                           std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , conns_(conns)
    , crypto_(crypto)
    , db_(db)
    , self_id_(self_id)
    , local_keys_(local_keys)
    , logger_(std::move(logger))
{
    load_from_db();
}

void GroupManager::load_from_db() {
    std::lock_guard lock{groups_mutex_};
    auto stored = db_.load_groups();
    for (auto& s : stored) {
        GroupInfo info;
        info.group_id       = s.group_id;
        info.name           = s.name;
        info.members        = s.members;
        info.is_local_admin = s.is_admin;
        info.created_at     = s.created_at;
        if (s.group_key.size() == crypto::AES_KEY_SIZE) {
            std::copy_n(s.group_key.begin(), crypto::AES_KEY_SIZE, info.group_key.begin());
        }
        groups_[s.group_id] = info;
    }
}

awaitable<GroupInfo> GroupManager::create_group(
    std::string name,
    std::vector<NodeId> members)
{
    GroupInfo grp;
    grp.group_id       = generate_uuid();
    grp.name           = std::move(name);
    grp.members        = std::move(members);
    if (!is_member(grp.group_id, self_id_)) {
        grp.members.push_back(self_id_);
    }
    grp.admin          = self_id_;
    grp.is_local_admin = true;
    grp.created_at     = now();

    // Generate random AES-256 group key
    auto raw_key = crypto_.random_bytes(crypto::AES_KEY_SIZE);
    std::copy_n(raw_key.begin(), crypto::AES_KEY_SIZE, grp.group_key.begin());

    // Save to DB
    storage::StoredGroup sg;
    sg.group_id   = grp.group_id;
    sg.name       = grp.name;
    sg.members    = grp.members;
    sg.group_key  = Bytes(grp.group_key.begin(), grp.group_key.end());
    sg.is_admin   = true;
    sg.created_at = grp.created_at;
    db_.save_group(sg);

    {
        std::lock_guard lock{groups_mutex_};
        groups_[grp.group_id] = grp;
    }

    logger_->info("Group '{}' created (id={})", grp.name, grp.group_id);
    co_return grp;
}

awaitable<void> GroupManager::add_member(
    const std::string& group_id,
    const NodeId& new_member,
    const crypto::Ed25519PubKey& member_pk)
{
    std::lock_guard lock{groups_mutex_};
    auto it = groups_.find(group_id);
    if (it == groups_.end()) co_return;

    it->second.members.push_back(new_member);
    db_.add_group_member(group_id, new_member);

    co_await send_membership_update(
        new_member, member_pk, it->second,
        p2p::proto::GroupEventType::MEMBER_ADDED, new_member);
}

awaitable<void> GroupManager::remove_member(
    const std::string& group_id,
    const NodeId& member)
{
    {
        std::lock_guard lock{groups_mutex_};
        auto it = groups_.find(group_id);
        if (it == groups_.end()) co_return;

        auto& mems = it->second.members;
        mems.erase(std::remove(mems.begin(), mems.end(), member), mems.end());
        db_.remove_group_member(group_id, member);
    }
    co_await rotate_key(group_id);
}

awaitable<void> GroupManager::dissolve_group(const std::string& group_id) {
    std::lock_guard lock{groups_mutex_};
    groups_.erase(group_id);
    db_.delete_group(group_id);
    co_return;
}

awaitable<void> GroupManager::rotate_key(const std::string& group_id) {
    std::lock_guard lock{groups_mutex_};
    auto it = groups_.find(group_id);
    if (it == groups_.end()) co_return;

    auto raw_key = crypto_.random_bytes(crypto::AES_KEY_SIZE);
    std::copy_n(raw_key.begin(), crypto::AES_KEY_SIZE, it->second.group_key.begin());
    db_.update_group_key(group_id, Bytes(raw_key.begin(), raw_key.end()));

    logger_->info("Group key rotated for {}", group_id);
}

std::optional<GroupInfo> GroupManager::find(const std::string& group_id) const {
    std::lock_guard lock{groups_mutex_};
    auto it = groups_.find(group_id);
    if (it != groups_.end()) return it->second;
    return std::nullopt;
}

std::vector<GroupInfo> GroupManager::all_groups() const {
    std::lock_guard lock{groups_mutex_};
    std::vector<GroupInfo> result;
    result.reserve(groups_.size());
    for (const auto& [id, g] : groups_) {
        result.push_back(g);
    }
    return result;
}

bool GroupManager::is_member(const std::string& group_id, const NodeId& node) const {
    std::lock_guard lock{groups_mutex_};
    auto it = groups_.find(group_id);
    if (it == groups_.end()) return false;
    return std::find(it->second.members.begin(), it->second.members.end(), node) != it->second.members.end();
}

void GroupManager::handle_membership_update(
    const NodeId& /*from*/,
    const std::string& group_id,
    uint8_t event_type,
    const NodeId& affected_id,
    ByteSpan encrypted_key,
    ByteSpan nonce)
{
    (void)event_type;
    (void)affected_id;
    (void)encrypted_key;
    (void)nonce;
    logger_->info("Received membership update for group {}", group_id);
}

std::optional<crypto::AesKey> GroupManager::get_group_key(const std::string& group_id) const {
    auto g = find(group_id);
    if (g) return g->group_key;
    return std::nullopt;
}

awaitable<void> GroupManager::send_membership_update(
    const NodeId& to,
    const crypto::Ed25519PubKey& /*to_pk*/,
    const GroupInfo& group,
    uint8_t event_type,
    const NodeId& affected_id)
{
    p2p::proto::Envelope env;
    env.set_version(PROTOCOL_VERSION);
    env.set_message_id(crypto_.random_uint64());
    env.set_timestamp_ms(now_ms());

    auto* mem = env.mutable_group_mem();
    mem->set_group_id(group.group_id);
    mem->set_event(static_cast<p2p::proto::GroupEventType>(event_type));
    mem->mutable_affected_id()->set_id(
        std::string(reinterpret_cast<const char*>(affected_id.data.data()), affected_id.data.size()));

    std::string serialized;
    env.SerializeToString(&serialized);
    conns_.send_to(to, Bytes(serialized.begin(), serialized.end()));
    co_return;
}

} // namespace p2p::chat
