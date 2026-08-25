#pragma once

// include/p2p/domain/messaging/Message.hpp

#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/messaging/MessageContent.hpp"

namespace p2p {

/// A domain chat message.
struct Message {
    MessageId      messageId;
    ConversationId conversationId;
    PeerId         sender;
    MessageContent content;
    Timestamp      timestamp;

    Message() noexcept = default;

    bool operator==(const Message& o) const noexcept {
        return messageId == o.messageId;
    }
};

}  // namespace p2p
