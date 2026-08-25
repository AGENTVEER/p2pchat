#pragma once

// include/p2p/domain/messaging/IMessagingService.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/messaging/MessageEnvelope.hpp"

#include <string>

namespace p2p {

class IMessagingService {
public:
    virtual ~IMessagingService() noexcept = default;

    [[nodiscard]] virtual Result<MessageId> sendMessage(const PeerId& peerId, std::string text) = 0;
    virtual void handleMessage(const MessageEnvelope& envelope) = 0;
    virtual void handleTyping(const ConversationId& convId, const PeerId& peerId, bool isTyping) = 0;
};

class ITypingNotifier {
public:
    virtual ~ITypingNotifier() noexcept = default;

    virtual void sendTyping(const ConversationId& conversationId, bool isTyping) = 0;
};

}  // namespace p2p
