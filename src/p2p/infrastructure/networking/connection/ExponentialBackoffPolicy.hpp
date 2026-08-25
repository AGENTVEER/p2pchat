#pragma once

// src/p2p/infrastructure/networking/connection/ExponentialBackoffPolicy.hpp

#include "p2p/domain/connection/IReconnectionPolicy.hpp"

#include <chrono>
#include <cstdint>

namespace p2p {

class ExponentialBackoffPolicy : public IReconnectionPolicy {
public:
    ExponentialBackoffPolicy(
        std::chrono::milliseconds baseDelay = std::chrono::milliseconds{500},
        std::chrono::milliseconds maxDelay = std::chrono::milliseconds{30000},
        std::uint32_t             maxAttempts = 10) noexcept
        : baseDelay_{baseDelay}, maxDelay_{maxDelay}, maxAttempts_{maxAttempts} {}

    [[nodiscard]] std::chrono::milliseconds delay(std::uint32_t attempt) const noexcept override;
    [[nodiscard]] bool                       shouldRetry(const Error& error) const noexcept override;
    [[nodiscard]] std::uint32_t              maxAttempts() const noexcept override { return maxAttempts_; }
    void                                     reset() noexcept override {}

private:
    std::chrono::milliseconds baseDelay_{500};
    std::chrono::milliseconds maxDelay_{30000};
    std::uint32_t             maxAttempts_{10};
};

class LinearBackoffPolicy : public IReconnectionPolicy {
public:
    LinearBackoffPolicy(
        std::chrono::milliseconds stepDelay = std::chrono::milliseconds{1000},
        std::uint32_t             maxAttempts = 5) noexcept
        : stepDelay_{stepDelay}, maxAttempts_{maxAttempts} {}

    [[nodiscard]] std::chrono::milliseconds delay(std::uint32_t attempt) const noexcept override;
    [[nodiscard]] bool                       shouldRetry(const Error& error) const noexcept override;
    [[nodiscard]] std::uint32_t              maxAttempts() const noexcept override { return maxAttempts_; }
    void                                     reset() noexcept override {}

private:
    std::chrono::milliseconds stepDelay_{1000};
    std::uint32_t             maxAttempts_{5};
};

}  // namespace p2p
