#pragma once

// include/p2p/common/Error.hpp
// Unified error model for the P2P Chat application.
// All error paths use Result<T> = std::expected<T, Error>.
// Exceptions are reserved for programmer errors and library failures
// that cannot be recovered from at the call site.

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace p2p {

/// Canonical error codes across all subsystems.
/// These are stable identifiers — do not reorder or reuse values.
enum class ErrorCode : std::uint32_t {
    // ── General ──────────────────────────────────────────────────────────────
    InvalidArgument = 1,
    NotFound = 2,
    AlreadyExists = 3,
    PermissionDenied = 4,
    Timeout = 5,
    Cancelled = 6,
    ResourceExhausted = 7,
    Internal = 8,
    Unsupported = 9,

    // ── Network ───────────────────────────────────────────────────────────────
    NetworkFailure = 100,
    ConnectionFailed = 101,
    ConnectionClosed = 102,
    AddressInUse = 103,
    NameResolutionFailed = 104,

    // ── Protocol ──────────────────────────────────────────────────────────────
    ProtocolViolation = 200,
    SerializationFailure = 201,
    DeserializationFailure = 202,
    FrameTooLarge = 203,
    InvalidFrameVersion = 204,
    InvalidMessageType = 205,

    // ── Security ──────────────────────────────────────────────────────────────
    HandshakeFailed = 300,
    AuthenticationFailed = 301,
    CryptoFailure = 302,
    InvalidSignature = 303,
    ReplayDetected = 304,
    KeyDerivationFailed = 305,

    // ── Connection State ─────────────────────────────────────────────────────
    InvalidState = 400,
    SendFailed = 401,

    // ── Persistence ───────────────────────────────────────────────────────────
    PersistenceFailure = 500,
    MigrationFailed = 501,
    DatabaseBusy = 502,
    ConstraintViolation = 503,

    // ── File Transfer ─────────────────────────────────────────────────────────
    FileNotFound = 600,
    FileReadFailed = 601,
    FileWriteFailed = 602,
    PathTraversal = 603,
    FileTooLarge = 604,
    HashMismatch = 605,
    DiskFull = 606,

    // ── DHT ───────────────────────────────────────────────────────────────────
    DhtQuotaExceeded = 700,
    DhtRecordExpired = 701,
    DhtLookupFailed = 702,
};

/// Returns a human-readable name for an error code.
[[nodiscard]] constexpr std::string_view errorCodeName(ErrorCode code) noexcept {
    switch (code) {
        case ErrorCode::InvalidArgument:      return "InvalidArgument";
        case ErrorCode::NotFound:             return "NotFound";
        case ErrorCode::AlreadyExists:        return "AlreadyExists";
        case ErrorCode::PermissionDenied:     return "PermissionDenied";
        case ErrorCode::Timeout:              return "Timeout";
        case ErrorCode::Cancelled:            return "Cancelled";
        case ErrorCode::ResourceExhausted:    return "ResourceExhausted";
        case ErrorCode::Internal:             return "Internal";
        case ErrorCode::Unsupported:          return "Unsupported";
        case ErrorCode::NetworkFailure:       return "NetworkFailure";
        case ErrorCode::ConnectionFailed:     return "ConnectionFailed";
        case ErrorCode::ConnectionClosed:     return "ConnectionClosed";
        case ErrorCode::AddressInUse:         return "AddressInUse";
        case ErrorCode::NameResolutionFailed: return "NameResolutionFailed";
        case ErrorCode::ProtocolViolation:    return "ProtocolViolation";
        case ErrorCode::SerializationFailure: return "SerializationFailure";
        case ErrorCode::DeserializationFailure: return "DeserializationFailure";
        case ErrorCode::FrameTooLarge:        return "FrameTooLarge";
        case ErrorCode::InvalidFrameVersion:  return "InvalidFrameVersion";
        case ErrorCode::InvalidMessageType:   return "InvalidMessageType";
        case ErrorCode::HandshakeFailed:      return "HandshakeFailed";
        case ErrorCode::AuthenticationFailed: return "AuthenticationFailed";
        case ErrorCode::CryptoFailure:        return "CryptoFailure";
        case ErrorCode::InvalidSignature:     return "InvalidSignature";
        case ErrorCode::ReplayDetected:       return "ReplayDetected";
        case ErrorCode::KeyDerivationFailed:  return "KeyDerivationFailed";
        case ErrorCode::InvalidState:         return "InvalidState";
        case ErrorCode::SendFailed:           return "SendFailed";
        case ErrorCode::PersistenceFailure:   return "PersistenceFailure";
        case ErrorCode::MigrationFailed:      return "MigrationFailed";
        case ErrorCode::DatabaseBusy:         return "DatabaseBusy";
        case ErrorCode::ConstraintViolation:  return "ConstraintViolation";
        case ErrorCode::FileNotFound:         return "FileNotFound";
        case ErrorCode::FileReadFailed:       return "FileReadFailed";
        case ErrorCode::FileWriteFailed:      return "FileWriteFailed";
        case ErrorCode::PathTraversal:        return "PathTraversal";
        case ErrorCode::FileTooLarge:         return "FileTooLarge";
        case ErrorCode::HashMismatch:         return "HashMismatch";
        case ErrorCode::DiskFull:             return "DiskFull";
        case ErrorCode::DhtQuotaExceeded:     return "DhtQuotaExceeded";
        case ErrorCode::DhtRecordExpired:     return "DhtRecordExpired";
        case ErrorCode::DhtLookupFailed:      return "DhtLookupFailed";
        default:                              return "UnknownError";
    }
}

/// Structured error carrying a code + human-readable context message.
/// Context must NOT contain secret material (keys, plaintexts, etc.).
struct Error {
    ErrorCode   code;
    std::string message;

    explicit Error(ErrorCode c) noexcept : code{c}, message{errorCodeName(c)} {}

    Error(ErrorCode c, std::string msg) noexcept
        : code{c}, message{std::move(msg)} {}

    /// Convenience factory.
    [[nodiscard]] static Error make(ErrorCode c, std::string msg = {}) {
        if (msg.empty()) return Error{c};
        return Error{c, std::move(msg)};
    }

    [[nodiscard]] std::string_view codeName() const noexcept {
        return errorCodeName(code);
    }

    [[nodiscard]] std::string toString() const {
        return std::string{codeName()} + ": " + message;
    }

    bool operator==(const Error& o) const noexcept { return code == o.code; }
    bool operator!=(const Error& o) const noexcept { return code != o.code; }
};

}  // namespace p2p
