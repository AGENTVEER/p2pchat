#pragma once

// include/p2p/ports/persistence/IConversationRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/ConversationId.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/messaging/Conversation.hpp"

#include <span>
#include <vector>

namespace p2p {

class IConversationRepository {
public:
    virtual ~IConversationRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>                      save(const Conversation& conv) = 0;
    [[nodiscard]] virtual Result<Conversation>              getById(const ConversationId& id) = 0;
    [[nodiscard]] virtual Result<Conversation>              findByParticipants(
        std::span<const PeerId> peers) = 0;
    [[nodiscard]] virtual Result<std::vector<Conversation>> listAll() = 0;
};

}  // namespace p2p
