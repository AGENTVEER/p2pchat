// src/p2p/application/group/GroupService.cpp

#include "p2p/application/group/GroupService.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/domain/events/GroupKeyRotatedEvent.hpp"

namespace p2p {

GroupService::GroupService(
    PeerId                              selfId,
    std::shared_ptr<IGroupRepository>   groupRepo,
    std::shared_ptr<GroupKeyManager>    keyManager,
    std::shared_ptr<IDeliveryManager>   deliveryManager,
    std::shared_ptr<IMessagingService>  messagingService,
    std::shared_ptr<EventBus>           eventBus) noexcept
    : selfId_{std::move(selfId)},
      groupRepo_{std::move(groupRepo)},
      keyManager_{std::move(keyManager)},
      deliveryManager_{std::move(deliveryManager)},
      messagingService_{std::move(messagingService)},
      eventBus_{std::move(eventBus)} {}

Result<GroupId> GroupService::createGroup(std::string name, std::span<const PeerId> members) {
    GroupId gId = GroupId::generate();
    Group group{gId, std::move(name), selfId_, 1};

    auto saveRes = groupRepo_->save(group);
    if (!saveRes.has_value()) return std::unexpected(saveRes.error());

    (void)groupRepo_->addMember(gId, GroupMember{selfId_, GroupRole::OWNER});
    for (const auto& member : members) {
        if (member != selfId_) {
            (void)groupRepo_->addMember(gId, GroupMember{member, GroupRole::MEMBER});
        }
    }

    auto keyRes = keyManager_->create(gId);
    if (!keyRes.has_value()) return std::unexpected(keyRes.error());

    return gId;
}

Result<MessageId> GroupService::sendMessage(const GroupId& groupId, std::string text) {
    auto grpRes = groupRepo_->getById(groupId);
    if (!grpRes.has_value()) return std::unexpected(grpRes.error());

    auto membersRes = groupRepo_->listMembers(groupId);
    if (!membersRes.has_value()) return std::unexpected(membersRes.error());

    std::vector<std::byte> plaintext(
        reinterpret_cast<const std::byte*>(text.data()),
        reinterpret_cast<const std::byte*>(text.data() + text.size())
    );

    auto encryptedPayload = keyManager_->encryptPayload(groupId, plaintext);
    if (!encryptedPayload.has_value()) return std::unexpected(encryptedPayload.error());

    MessageId msgId = MessageId::generate();
    MessageEnvelope envelope;
    envelope.messageId = msgId;
    envelope.sender = selfId_;
    std::copy_n(groupId.value.begin(), 16, envelope.conversationId.value.begin());
    envelope.type = MessageType::GROUP;
    envelope.timestamp = Timestamp::now();
    envelope.payload = std::move(*encryptedPayload);

    std::vector<PeerId> targets;
    for (const auto& m : *membersRes) {
        if (m.peerId != selfId_) {
            targets.push_back(m.peerId);
        }
    }

    if (deliveryManager_) {
        (void)deliveryManager_->deliver(envelope, targets);
    }

    return msgId;
}

Result<void> GroupService::addMember(const GroupId& groupId, const PeerId& peerId) {
    auto addRes = groupRepo_->addMember(groupId, GroupMember{peerId, GroupRole::MEMBER});
    if (!addRes.has_value()) return addRes;

    // Rotate group key upon member addition to ensure forward secrecy
    auto rotRes = keyManager_->rotate(groupId);
    if (rotRes.has_value()) {
        (void)groupRepo_->updateKeyVersion(groupId, rotRes->version());
        if (eventBus_) {
            eventBus_->publish(GroupKeyRotatedEvent{groupId, rotRes->version(), rotRes->createdAt()});
        }
    }
    return {};
}

Result<void> GroupService::removeMember(const GroupId& groupId, const PeerId& peerId) {
    auto remRes = groupRepo_->removeMember(groupId, peerId);
    if (!remRes.has_value()) return remRes;

    // Rotate group key immediately upon member removal to revoke access to future messages
    auto rotRes = keyManager_->rotate(groupId);
    if (rotRes.has_value()) {
        (void)groupRepo_->updateKeyVersion(groupId, rotRes->version());
        if (eventBus_) {
            eventBus_->publish(GroupKeyRotatedEvent{groupId, rotRes->version(), rotRes->createdAt()});
        }
    }
    return {};
}

}  // namespace p2p
