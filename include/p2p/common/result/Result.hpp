#pragma once

#include "p2p/common/error/Error.hpp"
#include <expected>
#include <type_traits>
#include <utility>

namespace p2p::common {

template <typename T>
class Result {
public:
    // Success constructors
    Result(const T& value) : state_(value) {}
    Result(T&& value) : state_(std::move(value)) {}

    // Error constructor
    Result(Error error) : state_(std::unexpected(std::move(error))) {}
    Result(ErrorCode code, std::string msg = "") 
        : state_(std::unexpected(Error(code, std::move(msg)))) {}

    [[nodiscard]] bool isOk() const noexcept { return state_.has_value(); }
    [[nodiscard]] bool isError() const noexcept { return !state_.has_value(); }
    [[nodiscard]] explicit operator bool() const noexcept { return isOk(); }

    [[nodiscard]] const T& value() const& { return state_.value(); }
    [[nodiscard]] T& value() & { return state_.value(); }
    [[nodiscard]] T&& value() && { return std::move(state_).value(); }

    [[nodiscard]] const Error& error() const& { return state_.error(); }
    [[nodiscard]] Error error() && { return std::move(state_).error(); }

    [[nodiscard]] const T* operator->() const noexcept { return &state_.value(); }
    [[nodiscard]] T* operator->() noexcept { return &state_.value(); }
    [[nodiscard]] const T& operator*() const& noexcept { return state_.value(); }
    [[nodiscard]] T& operator*() & noexcept { return state_.value(); }

private:
    std::expected<T, Error> state_;
};

// Specialization for Result<void>
template <>
class Result<void> {
public:
    Result() : state_() {}
    Result(Error error) : state_(std::unexpected(std::move(error))) {}
    Result(ErrorCode code, std::string msg = "") 
        : state_(std::unexpected(Error(code, std::move(msg)))) {}

    [[nodiscard]] bool isOk() const noexcept { return state_.has_value(); }
    [[nodiscard]] bool isError() const noexcept { return !state_.has_value(); }
    [[nodiscard]] explicit operator bool() const noexcept { return isOk(); }

    [[nodiscard]] const Error& error() const& { return state_.error(); }
    [[nodiscard]] Error error() && { return std::move(state_).error(); }

    static Result<void> ok() noexcept { return Result<void>(); }

private:
    std::expected<void, Error> state_;
};

} // namespace p2p::common
