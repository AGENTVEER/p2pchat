#pragma once

#include "p2p/runtime/NodeRuntime.hpp"

namespace p2p::runtime {

class NodeBuilder {
public:
    NodeBuilder() = default;

    NodeBuilder& withBootstrap(std::string addr, uint16_t port) {
        config_.bootstrapAddress = std::move(addr);
        config_.bootstrapPort = port;
        return *this;
    }

    NodeBuilder& withStun(std::string addr, uint16_t port) {
        config_.stunAddress = std::move(addr);
        config_.stunPort = port;
        return *this;
    }

    NodeBuilder& withTurn(std::string addr, uint16_t port) {
        config_.turnAddress = std::move(addr);
        config_.turnPort = port;
        return *this;
    }

    NodeBuilder& withDatabase(std::string path) {
        config_.databasePath = std::move(path);
        return *this;
    }

    NodeBuilder& withListenPort(uint16_t port) {
        config_.listenPorts = {port};
        return *this;
    }

    common::Result<std::shared_ptr<NodeRuntime>> build() {
        auto valRes = config_.validate();
        if (!valRes.isOk()) return valRes.error();
        return std::make_shared<NodeRuntime>(config_);
    }

private:
    Config config_{};
};

class NodeAPI {
public:
    explicit NodeAPI(std::shared_ptr<NodeRuntime> runtime) : runtime_(std::move(runtime)) {}

    common::Result<void> start() {
        return runtime_->start();
    }

    common::Result<void> stop() {
        return runtime_->stop();
    }

    common::Result<common::MessageId> sendMessage(const common::PeerId& peerId, std::string text) {
        return runtime_->messagingService()->sendMessage(peerId, std::move(text));
    }

    common::Result<common::MessageId> sendGroupMessage(const common::GroupId& groupId, std::string text) {
        return runtime_->groupService()->sendMessage(groupId, std::move(text));
    }

    common::Result<common::GroupId> createGroup(std::string name, const std::vector<common::PeerId>& members) {
        return runtime_->groupService()->createGroup(std::move(name), members);
    }

    common::Result<void> addGroupMember(const common::GroupId& groupId, const common::PeerId& peerId) {
        return runtime_->groupService()->addMember(groupId, peerId);
    }

    common::Result<void> removeGroupMember(const common::GroupId& groupId, const common::PeerId& peerId) {
        return runtime_->groupService()->removeMember(groupId, peerId);
    }

    common::Result<common::TransferId> sendFile(const common::PeerId& peerId, std::string_view path) {
        return runtime_->fileService()->sendFile(peerId, path);
    }

    common::Result<void> acceptFileTransfer(const common::TransferId& id) {
        return runtime_->fileService()->acceptTransfer(id);
    }

    common::Result<void> rejectFileTransfer(const common::TransferId& id) {
        return runtime_->fileService()->rejectTransfer(id);
    }

    common::Result<void> cancelFileTransfer(const common::TransferId& id) {
        return runtime_->fileService()->cancel(id);
    }

    common::Result<domain::PeerRecord> lookupPeer(const common::PeerId& peerId) {
        return runtime_->peerManager()->lookupPeer(peerId);
    }

    common::Result<void> connectToPeer(const common::PeerId& peerId) {
        return runtime_->peerManager()->connectToPeer(peerId);
    }

    [[nodiscard]] domain::NodeIdentity ownIdentity() const {
        return runtime_->identityService()->getIdentity();
    }

    [[nodiscard]] std::shared_ptr<events::EventBus> eventBus() const noexcept {
        return runtime_->eventBus();
    }

private:
    std::shared_ptr<NodeRuntime> runtime_;
};

} // namespace p2p::runtime
