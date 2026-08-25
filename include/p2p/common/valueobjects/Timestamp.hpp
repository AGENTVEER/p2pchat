#pragma once

// include/p2p/common/valueobjects/Timestamp.hpp
// Milliseconds since Unix epoch. Immutable value object.

#include <chrono>
#include <compare>
#include <cstdint>

namespace p2p {

struct Timestamp {
    std::int64_t epochMs{0};

    Timestamp() noexcept = default;
    explicit Timestamp(std::int64_t ms) noexcept : epochMs{ms} {}

    /// Current wall-clock time.
    [[nodiscard]] static Timestamp now() noexcept {
        using namespace std::chrono;
        return Timestamp{
            duration_cast<milliseconds>(
                system_clock::now().time_since_epoch()
            ).count()
        };
    }

    [[nodiscard]] bool isExpired(const Timestamp& nowTs) const noexcept {
        return epochMs > 0 && epochMs < nowTs.epochMs;
    }

    auto operator<=>(const Timestamp&) const noexcept = default;
    bool operator==(const Timestamp&) const noexcept = default;
};

}  // namespace p2p
