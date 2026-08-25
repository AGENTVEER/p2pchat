#pragma once

// include/p2p/common/Result.hpp
// Result<T> = std::expected<T, Error>
//
// All fallible operations return Result<T>. Exceptions are only used for
// truly exceptional programmer errors or unrecoverable library failures.
//
// Usage:
//   Result<int>  ok = 42;
//   Result<void> ok = {};
//   Result<int>  err = std::unexpected(Error{ErrorCode::NotFound, "..."});
//
//   auto r = someCall();
//   if (!r) return std::unexpected(r.error());
//   use(*r);

#include <expected>
#include <utility>

#include "p2p/common/Error.hpp"

namespace p2p {

/// Primary result type. T may be void.
template <typename T>
using Result = std::expected<T, Error>;

/// Convenience factory for success values.
template <typename T>
[[nodiscard]] Result<T> ok(T&& value) {
    return Result<T>{std::forward<T>(value)};
}

/// Convenience factory for a void success.
[[nodiscard]] inline Result<void> ok() {
    return Result<void>{};
}

/// Convenience factory for error values.
template <typename T = void>
[[nodiscard]] Result<T> err(Error e) {
    return Result<T>{std::unexpected(std::move(e))};
}

/// Convenience factory taking ErrorCode directly.
template <typename T = void>
[[nodiscard]] Result<T> err(ErrorCode code, std::string msg = {}) {
    return err<T>(Error::make(code, std::move(msg)));
}

}  // namespace p2p
