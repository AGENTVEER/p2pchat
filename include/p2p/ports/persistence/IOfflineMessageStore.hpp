#pragma once

// include/p2p/ports/persistence/IOfflineMessageStore.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/messaging/MessageEnvelope.hpp"

#include <cstdint>
#include <vector>

namespace p2p {

class IOfflineMessageStore {
public:
    virtual ~IOfflineMessageStore() noexcept = default;

    [[nodiscard]] virtual Result<void>                         store(const PeerId& target, const MessageEnvelope& envelope) = 0;
    [[nodiscard]] virtual Result<std::vector<MessageEnvelope>> retrieve(const PeerId& peerId) = 0;
    [[nodiscard]] virtual Result<void>                         deleteForPeer(const PeerId& peerId) = 0;
    [[nodiscard]] virtual Result<int>                          deleteExpired(std::int64_t nowMs) = 0;
};

}  // namespace p2p
