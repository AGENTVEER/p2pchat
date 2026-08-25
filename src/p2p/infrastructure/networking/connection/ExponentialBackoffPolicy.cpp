// src/p2p/infrastructure/networking/connection/ExponentialBackoffPolicy.cpp

#include "p2p/infrastructure/networking/connection/ExponentialBackoffPolicy.hpp"

#include <algorithm>

namespace p2p {

std::chrono::milliseconds ExponentialBackoffPolicy::delay(std::uint32_t attempt) const noexcept {
    if (attempt == 0) return baseDelay_;
    std::uint64_t multiplier = 1ULL << std::min(attempt, 30U);
    auto calculated = baseDelay_ * multiplier;
    return std::min(calculated, maxDelay_);
}

bool ExponentialBackoffPolicy::shouldRetry(const Error& error) const noexcept {
    // Non-retryable security and auth errors
    if (error.code == ErrorCode::AuthenticationFailed ||
        error.code == ErrorCode::PermissionDenied   ||
        error.code == ErrorCode::Cancelled) {
        return false;
    }
    return true;
}

std::chrono::milliseconds LinearBackoffPolicy::delay(std::uint32_t attempt) const noexcept {
    return stepDelay_ * (attempt + 1);
}

bool LinearBackoffPolicy::shouldRetry(const Error& error) const noexcept {
    if (error.code == ErrorCode::AuthenticationFailed ||
        error.code == ErrorCode::PermissionDenied   ||
        error.code == ErrorCode::Cancelled) {
        return false;
    }
    return true;
}

}  // namespace p2p
