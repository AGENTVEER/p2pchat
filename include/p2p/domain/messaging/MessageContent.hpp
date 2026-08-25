#pragma once

// include/p2p/domain/messaging/MessageContent.hpp

#include <string>

namespace p2p {

struct MessageContent {
    std::string text;

    MessageContent() noexcept = default;
    explicit MessageContent(std::string t) : text{std::move(t)} {}

    bool operator==(const MessageContent&) const noexcept = default;
};

}  // namespace p2p
