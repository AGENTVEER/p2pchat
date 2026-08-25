// src/p2p/api/NodeAPI.cpp

#include "p2p/api/NodeAPI.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

NodeAPI::NodeAPI(std::unique_ptr<NodeRuntime> runtime) noexcept
    : runtime_{std::move(runtime)} {}

NodeAPI::~NodeAPI() {
    stop();
}

Result<void> NodeAPI::start() {
    return runtime_->start();
}

void NodeAPI::stop() {
    runtime_->stop();
}

bool NodeAPI::isRunning() const noexcept {
    return runtime_->isRunning();
}

PeerId NodeAPI::selfId() const {
    auto& c = runtime_->components();
    if (c.identityService) {
        auto res = c.identityService->identity();
        if (res.has_value()) return res->peerId;
    }
    return {};
}

// ── Peers ──────────────────────────────────────────────────────────────────────

Result<void> NodeAPI::connectToPeer(const PeerId& peerId, std::span<const PeerEndpoint> endpoints) {
    auto& c = runtime_->components();
    if (!c.connectionManager) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Connection manager not initialised"));
    }
    return c.connectionManager->connect(peerId, endpoints);
}

void NodeAPI::disconnectFromPeer(const PeerId& peerId) {
    auto& c = runtime_->components();
    if (c.connectionManager) c.connectionManager->disconnect(peerId);
}

Result<std::vector<PeerRecord>> NodeAPI::listPeers() {
    auto& c = runtime_->components();
    if (!c.peerManager) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Peer manager not initialised"));
    }
    return c.peerManager->listPeers();
}

Result<PeerRecord> NodeAPI::discoverPeer(const PeerId& peerId) {
    auto& c = runtime_->components();
    if (!c.peerManager) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Peer manager not initialised"));
    }
    return c.peerManager->discover(peerId);
}

Result<void> NodeAPI::joinDHTNetwork(const PeerEndpoint& bootstrap) {
    auto& c = runtime_->components();
    if (!c.kademliaService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "DHT service not initialised"));
    }
    return c.kademliaService->joinNetwork(bootstrap);
}

// ── Messaging ──────────────────────────────────────────────────────────────────

Result<MessageId> NodeAPI::sendMessage(const PeerId& peerId, std::string text) {
    auto& c = runtime_->components();
    if (!c.messagingService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Messaging service not initialised"));
    }
    return c.messagingService->sendMessage(peerId, std::move(text));
}

void NodeAPI::sendTypingIndicator(const PeerId& peerId, bool isTyping) {
    auto& c = runtime_->components();
    if (c.messagingService) {
        ConversationId convId{};
        c.messagingService->sendTyping(convId, isTyping);
    }
}

// ── Groups ─────────────────────────────────────────────────────────────────────

Result<GroupId> NodeAPI::createGroup(std::string name, std::span<const PeerId> members) {
    auto& c = runtime_->components();
    if (!c.groupService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Group service not initialised"));
    }
    return c.groupService->createGroup(std::move(name), members);
}

Result<MessageId> NodeAPI::sendGroupMessage(const GroupId& groupId, std::string text) {
    auto& c = runtime_->components();
    if (!c.groupService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Group service not initialised"));
    }
    return c.groupService->sendMessage(groupId, std::move(text));
}

Result<void> NodeAPI::addGroupMember(const GroupId& groupId, const PeerId& peerId) {
    auto& c = runtime_->components();
    if (!c.groupService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Group service not initialised"));
    }
    return c.groupService->addMember(groupId, peerId);
}

Result<void> NodeAPI::removeGroupMember(const GroupId& groupId, const PeerId& peerId) {
    auto& c = runtime_->components();
    if (!c.groupService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Group service not initialised"));
    }
    return c.groupService->removeMember(groupId, peerId);
}

// ── File Transfer ──────────────────────────────────────────────────────────────

Result<TransferId> NodeAPI::sendFile(const PeerId& peerId, std::string filePath) {
    auto& c = runtime_->components();
    if (!c.fileService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "File service not initialised"));
    }
    return c.fileService->sendFile(peerId, std::move(filePath));
}

Result<void> NodeAPI::acceptFileTransfer(const TransferId& transferId) {
    auto& c = runtime_->components();
    if (!c.fileService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "File service not initialised"));
    }
    return c.fileService->acceptTransfer(transferId);
}

Result<void> NodeAPI::rejectFileTransfer(const TransferId& transferId) {
    auto& c = runtime_->components();
    if (!c.fileService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "File service not initialised"));
    }
    return c.fileService->rejectTransfer(transferId);
}

Result<void> NodeAPI::cancelFileTransfer(const TransferId& transferId) {
    auto& c = runtime_->components();
    if (!c.fileService) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "File service not initialised"));
    }
    return c.fileService->cancel(transferId);
}

// ── Events ─────────────────────────────────────────────────────────────────────

void NodeAPI::unsubscribe(SubscriptionId id) {
    auto& c = runtime_->components();
    if (c.eventBus) c.eventBus->unsubscribe(id);
}

}  // namespace p2p
