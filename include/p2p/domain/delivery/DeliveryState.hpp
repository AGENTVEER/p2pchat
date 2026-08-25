#pragma once

// include/p2p/domain/delivery/DeliveryState.hpp

#include <cstdint>
#include <string_view>

namespace p2p {

enum class DeliveryState : std::uint8_t {
    PENDING   = 0,
    SENDING   = 1,
    SENT      = 2,
    DELIVERED = 3,
    READ      = 4,
    FAILED    = 5,
    EXPIRED   = 6,
};

[[nodiscard]] constexpr std::string_view toString(DeliveryState s) noexcept {
    switch (s) {
        case DeliveryState::PENDING:   return "PENDING";
        case DeliveryState::SENDING:   return "SENDING";
        case DeliveryState::SENT:      return "SENT";
        case DeliveryState::DELIVERED: return "DELIVERED";
        case DeliveryState::READ:      return "READ";
        case DeliveryState::FAILED:    return "FAILED";
        case DeliveryState::EXPIRED:   return "EXPIRED";
        default:                       return "UNKNOWN";
    }
}

}  // namespace p2p
