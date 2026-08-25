#pragma once

// include/p2p/domain/file_transfer/TransferStatus.hpp

#include <cstdint>
#include <string_view>

namespace p2p {

enum class TransferStatus : std::uint8_t {
    PENDING   = 0,
    ACTIVE    = 1,
    PAUSED    = 2,
    VERIFYING = 3,
    COMPLETE  = 4,
    FAILED    = 5,
    ABORTED   = 6,
};

enum class TransferDirection : std::uint8_t {
    SEND    = 0,
    RECEIVE = 1,
};

enum class TransferEvent : std::uint8_t {
    START           = 0,
    PAUSE           = 1,
    RESUME          = 2,
    CHUNK_COMPLETE  = 3,
    ALL_CHUNKS_DONE = 4,
    VERIFIED        = 5,
    VERIFY_FAILED   = 6,
    CANCEL          = 7,
    ERROR           = 8,
};

[[nodiscard]] constexpr std::string_view toString(TransferStatus s) noexcept {
    switch (s) {
        case TransferStatus::PENDING:   return "PENDING";
        case TransferStatus::ACTIVE:    return "ACTIVE";
        case TransferStatus::PAUSED:    return "PAUSED";
        case TransferStatus::VERIFYING: return "VERIFYING";
        case TransferStatus::COMPLETE:  return "COMPLETE";
        case TransferStatus::FAILED:    return "FAILED";
        case TransferStatus::ABORTED:   return "ABORTED";
        default:                        return "UNKNOWN";
    }
}

[[nodiscard]] constexpr std::string_view toString(TransferDirection d) noexcept {
    switch (d) {
        case TransferDirection::SEND:    return "SEND";
        case TransferDirection::RECEIVE: return "RECEIVE";
        default:                         return "UNKNOWN";
    }
}

}  // namespace p2p
