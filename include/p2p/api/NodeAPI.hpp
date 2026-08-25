#pragma once

// include/p2p/api/NodeAPI.hpp

/**
 * NodeAPI — Public facade for the P2P Chat node.
 *
 * This is the single surface that embedders (CLI, GUI, tests) interact with.
 * All methods are thread-safe; the implementation delegates to the internal
 * subsystem components assembled by NodeBuilder / NodeRuntime.
 */

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/GroupId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/composition/NodeRuntime.hpp"
#include "p2p/domain/events/IEventSubscriber.hpp"
#include "p2p/domain/peer/PeerEndpoint.hpp"
#include "p2p/domain/peer/PeerRecord.hpp"

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace p2p {

class NodeAPI {
public:
    explicit NodeAPI(std::unique_ptr<NodeRuntime> runtime) noexcept;
    ~NodeAPI();

    // ── Lifecycle ──────────────────────────────────────────────────────────────
    [[nodiscard]] Result<void> start();
    void                       stop();
    [[nodiscard]] bool         isRunning() const noexcept;
    [[nodiscard]] PeerId       selfId() const;

    // ── Peers ──────────────────────────────────────────────────────────────────
    [[nodiscard]] Result<void>                    connectToPeer(const PeerId& peerId, std::span<const PeerEndpoint> endpoints);
    void                                          disconnectFromPeer(const PeerId& peerId);
    [[nodiscard]] Result<std::vector<PeerRecord>> listPeers();
    [[nodiscard]] Result<PeerRecord>              discoverPeer(const PeerId& peerId);
    [[nodiscard]] Result<void>                    joinDHTNetwork(const PeerEndpoint& bootstrap);

    // ── Messaging ─────────────────────────────────────────────────────────────
    [[nodiscard]] Result<MessageId> sendMessage(const PeerId& peerId, std::string text);
    void                            sendTypingIndicator(const PeerId& peerId, bool isTyping);

    // ── Groups ────────────────────────────────────────────────────────────────
    [[nodiscard]] Result<GroupId>   createGroup(std::string name, std::span<const PeerId> members);
    [[nodiscard]] Result<MessageId> sendGroupMessage(const GroupId& groupId, std::string text);
    [[nodiscard]] Result<void>      addGroupMember(const GroupId& groupId, const PeerId& peerId);
    [[nodiscard]] Result<void>      removeGroupMember(const GroupId& groupId, const PeerId& peerId);

    // ── File Transfer ─────────────────────────────────────────────────────────
    [[nodiscard]] Result<TransferId> sendFile(const PeerId& peerId, std::string filePath);
    [[nodiscard]] Result<void>       acceptFileTransfer(const TransferId& transferId);
    [[nodiscard]] Result<void>       rejectFileTransfer(const TransferId& transferId);
    [[nodiscard]] Result<void>       cancelFileTransfer(const TransferId& transferId);

    // ── Events ────────────────────────────────────────────────────────────────
    template <typename EventT>
    SubscriptionId on(std::function<void(const EventT&)> handler) {
        return runtime_->components().eventBus->template subscribe<EventT>(std::move(handler));
    }
    void unsubscribe(SubscriptionId id);

private:
    std::unique_ptr<NodeRuntime> runtime_;
};

}  // namespace p2p
