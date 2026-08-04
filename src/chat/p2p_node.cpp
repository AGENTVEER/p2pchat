// ============================================================
// chat/p2p_node.cpp
// Orchestrator wiring all components together
// ============================================================

#include "chat/p2p_node.hpp"

#include <iostream>
#include <spdlog/spdlog.h>

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/use_awaitable.hpp>

#include "network/io_context_pool.hpp"
#include "storage/database.hpp"
#include "nat/nat_traversal.hpp"
#include "transport/connection_manager.hpp"
#include "dht/dht_node.hpp"
#include "chat/message_router.hpp"
#include "chat/group_manager.hpp"
#include "chat/file_transfer.hpp"
#include "common/logger.hpp"

namespace p2p {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;

P2PNode::P2PNode(const Config& cfg)
    : cfg_(cfg)
    , alias_(cfg.node_alias)
{
    log::init(cfg_.log_file);
    logger_ = log::get("P2PNode");
}

P2PNode::~P2PNode() {
    stop();
}

void P2PNode::init() {
    crypto_ = std::make_unique<crypto::CryptoManager>();
    db_     = std::make_unique<storage::Database>(cfg_.db_filename);

    auto existing_id = db_->load_identity();
    if (existing_id) {
        alias_    = existing_id->alias;
        identity_ = crypto_->load_identity(existing_id->ed25519_seed);
        logger_->info("Loaded existing identity: alias='{}'", alias_);
    } else {
        identity_ = crypto_->generate_identity();
        storage::StoredIdentity new_id;
        new_id.alias          = alias_;
        new_id.ed25519_seed   = Bytes(identity_.sec.begin(), identity_.sec.begin() + 32);
        new_id.ed25519_pubkey = Bytes(identity_.pub.begin(), identity_.pub.end());
        db_->save_identity(new_id);
        logger_->info("Generated new identity: alias='{}'", alias_);
    }

    self_id_ = crypto_->node_id_from_pubkey(identity_.pub);
    logger_->info("Node ID: {}", self_id_.to_hex());

    io_pool_ = std::make_unique<network::IoContextPool>(2);
    auto& ioc = io_pool_->next_context();

    nat_   = std::make_unique<nat::NatTraversal>(ioc, cfg_, logger_);
    conns_ = std::make_unique<transport::ConnectionManager>(ioc, *crypto_, cfg_, logger_);
    dht_   = std::make_unique<dht::DhtNode>(ioc, self_id_, *conns_, cfg_, logger_);
    router_ = std::make_unique<chat::MessageRouter>(ioc, *conns_, *dht_, *crypto_, *db_, cfg_, logger_);
    groups_ = std::make_unique<chat::GroupManager>(ioc, *conns_, *crypto_, *db_, self_id_, identity_, logger_);
    files_  = std::make_unique<chat::FileTransferManager>(ioc, *conns_, *crypto_, *db_, cfg_, identity_, logger_);
}

void P2PNode::start() {
    io_pool_->run();
    auto& ioc = io_pool_->next_context();

    asio::co_spawn(ioc, [this]() -> awaitable<void> {
        co_await conns_->start_accept(cfg_.tcp_port);
    }, asio::detached);

    asio::co_spawn(ioc, [this]() -> awaitable<void> {
        co_await dht_->start();
    }, asio::detached);

    // Bootstrap if nodes configured
    if (!cfg_.bootstrap_nodes.empty()) {
        std::vector<NodeInfo> b_nodes;
        for (const auto& bn : cfg_.bootstrap_nodes) {
            NodeInfo ni;
            ni.endpoint = Endpoint{bn.host, bn.port};
            b_nodes.push_back(ni);
        }
        asio::co_spawn(ioc, [this, b_nodes]() -> awaitable<void> {
            co_await dht_->bootstrap(b_nodes);
        }, asio::detached);
    }

    router_->start();

    // Attach callbacks
    if (on_msg_cb_)        router_->on_private_message(on_msg_cb_);
    if (on_group_msg_cb_)  router_->on_group_message(on_group_msg_cb_);
    if (on_file_cb_)       files_->on_progress(on_file_cb_);
    if (on_presence_cb_)   router_->on_presence(on_presence_cb_);
    if (on_delivery_cb_)   router_->on_delivery_status(on_delivery_cb_);

    logger_->info("P2PNode fully started and online!");
}

void P2PNode::stop() {
    if (router_) router_->stop();
    if (dht_)    dht_->stop();
    if (conns_)  conns_->stop();
    if (io_pool_) io_pool_->stop();
}

std::string P2PNode::send_message(const std::string& recipient_hex_id, const std::string& text) {
    NodeId target = NodeId::from_hex(recipient_hex_id);
    crypto::Ed25519PubKey dummy_pk{};
    auto& ioc = io_pool_->next_context();

    std::string msg_id;
    asio::co_spawn(ioc, [this, target, dummy_pk, text, &msg_id]() -> awaitable<void> {
        msg_id = co_await router_->send_private(target, dummy_pk, text);
    }, asio::detached);

    return msg_id;
}

std::string P2PNode::create_group(const std::string& name, const std::vector<std::string>& member_hex_ids) {
    std::vector<NodeId> members;
    for (const auto& hex : member_hex_ids) {
        members.push_back(NodeId::from_hex(hex));
    }
    auto& ioc = io_pool_->next_context();
    std::string group_id;
    asio::co_spawn(ioc, [this, name, members, &group_id]() -> awaitable<void> {
        auto g = co_await groups_->create_group(name, members);
        group_id = g.group_id;
    }, asio::detached);

    return group_id;
}

std::string P2PNode::send_group_message(const std::string& group_id, const std::string& text) {
    auto& ioc = io_pool_->next_context();
    std::string msg_id;
    asio::co_spawn(ioc, [this, group_id, text, &msg_id]() -> awaitable<void> {
        msg_id = co_await router_->send_group(group_id, text);
    }, asio::detached);
    return msg_id;
}

std::string P2PNode::send_file(const std::string& recipient_hex_id, const std::string& file_path) {
    NodeId target = NodeId::from_hex(recipient_hex_id);
    crypto::Ed25519PubKey dummy_pk{};
    auto& ioc = io_pool_->next_context();
    std::string transfer_id;
    asio::co_spawn(ioc, [this, target, dummy_pk, file_path, &transfer_id]() -> awaitable<void> {
        transfer_id = co_await files_->send_file(target, dummy_pk, file_path);
    }, asio::detached);
    return transfer_id;
}

const NodeId& P2PNode::self_id() const noexcept { return self_id_; }
std::string P2PNode::self_id_hex() const { return self_id_.to_hex(); }
std::string P2PNode::alias() const noexcept { return alias_; }

void P2PNode::on_message_received(chat::OnPrivateMessage cb) { on_msg_cb_ = std::move(cb); }
void P2PNode::on_group_message_received(chat::OnGroupMessage cb) { on_group_msg_cb_ = std::move(cb); }
void P2PNode::on_file_progress(chat::ProgressCallback cb) { on_file_cb_ = std::move(cb); }
void P2PNode::on_presence_update(chat::OnPresenceUpdate cb) { on_presence_cb_ = std::move(cb); }
void P2PNode::on_delivery_status(chat::OnDeliveryStatus cb) { on_delivery_cb_ = std::move(cb); }

} // namespace p2p
