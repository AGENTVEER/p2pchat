#pragma once

// include/p2p/domain/messaging/Conversation.hpp

#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"

#include <optional>
#include <vector>

namespace p2p {

/// Direct or group chat conversation entity.
struct Conversation {
    ConversationId           conversationId;
    std::vector<PeerId>      participants;
    Timestamp                createdAt;
    std::optional<MessageId> lastMessageId;

    Conversation() noexcept = default;

    bool operator==(const Conversation& o) const noexcept {
        return conversationId == o.conversationId;
    }
};

}  // namespace p2p
