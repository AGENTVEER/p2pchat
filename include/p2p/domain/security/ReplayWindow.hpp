#pragma once

// include/p2p/domain/security/ReplayWindow.hpp
// Sliding-window replay protection for sequence numbers.
//
// Security model:
//   - Accepts packets with sequence numbers not seen before
//   - Rejects packets with sequence numbers already seen
//   - Rejects packets too far behind the current window
//   - Window size: 64 bits (covers sequences [highest - 63, highest])
//
// Thread safety:
//   NOT thread-safe. Must be owned exclusively by the receive path.
//   See SecureSession.ReceiveCryptoState for the synchronisation boundary.

#include <cstdint>

namespace p2p {

/// 64-slot sliding window replay protection.
///
/// Implementation uses a 64-bit bitmask where bit i represents whether
/// sequence (highest - i) has been received. Bit 0 = highest, bit 63 = oldest.
class ReplayWindow {
public:
    static constexpr std::uint64_t WINDOW_SIZE = 64;

    ReplayWindow() noexcept = default;

    /// Check whether a sequence number should be accepted.
    /// Returns true if the sequence is new and in-window, false if it is
    /// a duplicate or too old.
    ///
    /// Does NOT advance the window. Call advance() after successful decryption.
    [[nodiscard]] bool accept(std::uint64_t sequence) const noexcept;

    /// Advance the window to include the given sequence number and mark it received.
    /// Must only be called after accept() returned true and decryption succeeded.
    void advance(std::uint64_t sequence) noexcept;

    /// Returns the highest sequence number seen so far.
    [[nodiscard]] std::uint64_t highestSeq() const noexcept { return highestSeq_; }

    /// Returns the raw window bitmap (for testing).
    [[nodiscard]] std::uint64_t windowBits() const noexcept { return windowBits_; }

private:
    std::uint64_t highestSeq_{0};
    std::uint64_t windowBits_{0};  ///< bit i set → (highestSeq_ - i) received
    bool          initialized_{false};
};

}  // namespace p2p
