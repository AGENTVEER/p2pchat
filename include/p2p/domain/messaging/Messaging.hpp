#pragma once

#include "p2p/common/types/Types.hpp"
#include <string>
#include <vector>

namespace p2p::domain {

struct MessageContent {
    std::string text;
};

struct Message {
    common::MessageId messageId{};
    common::ConversationId conversationId{};
    common::PeerId sender{};
    MessageContent content{};
    common::Timestamp timestamp{};

    [[nodiscard]] constexpr bool operator==(const Message& other) const noexcept = default;
};

struct Conversation {
    common::ConversationId conversationId{};
    std::vector<common::PeerId> participants{};
    common::Timestamp createdAt{};
    common::MessageId lastMessageId{};

    [[nodiscard]] constexpr bool operator==(const Conversation& other) const noexcept = default;
};

struct MessageEnvelope {
    common::MessageId messageId{};
    common::PeerId sender{};
    common::ConversationId conversationId{};
    common::MessageType type{common::MessageType::Chat};
    common::Timestamp timestamp{};
    std::vector<uint8_t> payload{};

    [[nodiscard]] constexpr bool operator==(const MessageEnvelope& other) const noexcept = default;
};

} // namespace p2p::domain
