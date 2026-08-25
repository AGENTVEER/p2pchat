// src/p2p/domain/security/ReplayWindow.cpp

#include "p2p/domain/security/ReplayWindow.hpp"

namespace p2p {

bool ReplayWindow::accept(std::uint64_t sequence) const noexcept {
    if (!initialized_) {
        // First packet always accepted
        return true;
    }

    if (sequence > highestSeq_) {
        // Ahead of the window — always accept (new highest)
        return true;
    }

    // How far behind the highest sequence is this packet?
    std::uint64_t diff = highestSeq_ - sequence;

    if (diff >= WINDOW_SIZE) {
        // Too old — outside the window, reject
        return false;
    }

    // In window — check if already received
    std::uint64_t bit = std::uint64_t{1} << diff;
    return (windowBits_ & bit) == 0;  // 0 = not yet received → accept
}

void ReplayWindow::advance(std::uint64_t sequence) noexcept {
    if (!initialized_) {
        // First packet: initialise window
        highestSeq_  = sequence;
        windowBits_  = 1;  // bit 0 = highestSeq_ received
        initialized_ = true;
        return;
    }

    if (sequence > highestSeq_) {
        // Advance the window forward
        std::uint64_t shift = sequence - highestSeq_;
        if (shift >= WINDOW_SIZE) {
            // Window has jumped far ahead — reset
            windowBits_ = 1;
        } else {
            windowBits_ = (windowBits_ << shift) | 1;
        }
        highestSeq_ = sequence;
    } else {
        // Within window: mark the bit
        std::uint64_t diff = highestSeq_ - sequence;
        windowBits_ |= (std::uint64_t{1} << diff);
    }
}

}  // namespace p2p
