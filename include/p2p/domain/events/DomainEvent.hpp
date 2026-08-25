#pragma once

// include/p2p/domain/events/DomainEvent.hpp

#include "p2p/common/valueobjects/Timestamp.hpp"

#include <cstdint>
#include <string_view>

namespace p2p {

/// Base interface for domain events dispatched via EventBus.
class DomainEvent {
public:
    virtual ~DomainEvent() noexcept = default;

    [[nodiscard]] virtual Timestamp        timestamp() const noexcept = 0;
    [[nodiscard]] virtual std::string_view eventType() const noexcept = 0;
};

struct SubscriptionId {
    std::uint64_t value{0};

    bool operator==(const SubscriptionId&) const noexcept = default;
};

}  // namespace p2p
