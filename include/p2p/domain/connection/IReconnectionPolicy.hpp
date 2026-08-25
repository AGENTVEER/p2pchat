#pragma once

// include/p2p/domain/connection/IReconnectionPolicy.hpp

#include "p2p/common/Error.hpp"

#include <chrono>
#include <cstdint>

namespace p2p {

/// Strategy interface for connection retry delays and policy decisions.
class IReconnectionPolicy {
public:
    virtual ~IReconnectionPolicy() noexcept = default;

    /// Calculate the backoff delay for the given attempt index (0-indexed).
    [[nodiscard]] virtual std::chrono::milliseconds delay(std::uint32_t attempt) const noexcept = 0;

    /// Decide whether an error is retryable.
    [[nodiscard]] virtual bool shouldRetry(const Error& error) const noexcept = 0;

    /// Maximum allowed retry attempts.
    [[nodiscard]] virtual std::uint32_t maxAttempts() const noexcept = 0;

    /// Reset internal state.
    virtual void reset() noexcept = 0;
};

}  // namespace p2p
