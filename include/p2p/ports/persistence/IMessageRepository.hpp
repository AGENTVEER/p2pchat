#pragma once

// include/p2p/ports/persistence/IMessageRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/MessageId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/delivery/DeliveryState.hpp"
#include "p2p/domain/messaging/Message.hpp"

#include <cstdint>
#include <vector>

namespace p2p {

class IMessageRepository {
public:
    virtual ~IMessageRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>                 save(const Message& msg) = 0;
    [[nodiscard]] virtual Result<Message>              getById(const MessageId& id) = 0;
    [[nodiscard]] virtual Result<std::vector<Message>> listByConversation(
        const ConversationId& convId, int limit, int offset) = 0;
    [[nodiscard]] virtual Result<void>                 updateStatus(
        const MessageId& msgId, const PeerId& peerId, DeliveryState status) = 0;
    [[nodiscard]] virtual Result<int>                  deleteExpired(std::int64_t beforeMs) = 0;
};

}  // namespace p2p
