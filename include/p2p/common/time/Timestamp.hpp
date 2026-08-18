#pragma once

#include <cstdint>
#include <chrono>

namespace p2p::common {

class Timestamp {
public:
    int64_t epochMs{0};

    constexpr Timestamp() noexcept = default;
    constexpr explicit Timestamp(int64_t ms) noexcept : epochMs(ms) {}

    [[nodiscard]] static Timestamp now() noexcept {
        const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();
        return Timestamp(now_ms);
    }

    [[nodiscard]] constexpr bool operator==(const Timestamp& other) const noexcept = default;
    [[nodiscard]] constexpr auto operator<=>(const Timestamp& other) const noexcept = default;
};

} // namespace p2p::common
