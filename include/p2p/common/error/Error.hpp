#pragma once

#include <string>
#include <string_view>
#include <format>

namespace p2p::common {

enum class ErrorCode {
    Success = 0,
    InvalidArguments,
    NotFound,
    AlreadyExists,
    Unauthorized,
    CryptoError,
    SignatureInvalid,
    NetworkError,
    ConnectionFailed,
    ConnectionClosed,
    Timeout,
    HandshakeFailed,
    StorageQuotaExceeded,
    DatabaseError,
    ProtocolViolation,
    TransferFailed,
    StateTransitionInvalid,
    InternalError
};

class Error {
public:
    Error() : code_(ErrorCode::Success) {}
    explicit Error(ErrorCode code, std::string message = "")
        : code_(code), message_(std::move(message)) {}

    [[nodiscard]] ErrorCode code() const noexcept { return code_; }
    [[nodiscard]] const std::string& message() const noexcept { return message_; }
    [[nodiscard]] bool ok() const noexcept { return code_ == ErrorCode::Success; }
    [[nodiscard]] explicit operator bool() const noexcept { return !ok(); }

    [[nodiscard]] std::string toString() const {
        if (message_.empty()) {
            return std::format("Error({})", static_cast<int>(code_));
        }
        return std::format("Error({}: {})", static_cast<int>(code_), message_);
    }

private:
    ErrorCode code_;
    std::string message_;
};

} // namespace p2p::common
