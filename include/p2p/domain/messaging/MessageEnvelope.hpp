#pragma once

// include/p2p/domain/messaging/MessageEnvelope.hpp

#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/domain/protocol/MessageType.hpp"

#include <cstddef>
#include <vector>

namespace p2p {

/// Encapsulates application payload and routing metadata for transport / offline storage.
struct MessageEnvelope {
    MessageId              messageId;
    PeerId                 sender;
    ConversationId         conversationId;
    MessageType            type{MessageType::CHAT};
    Timestamp              timestamp;
    std::vector<std::byte> payload;

    MessageEnvelope() noexcept = default;

    bool operator==(const MessageEnvelope& o) const noexcept {
        return messageId == o.messageId;
    }
};

}  // namespace p2p
