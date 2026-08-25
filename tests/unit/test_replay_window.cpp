// tests/unit/test_replay_window.cpp

#include <gtest/gtest.h>
#include "p2p/domain/security/ReplayWindow.hpp"

namespace p2p::tests {

TEST(ReplayWindow, AcceptsSequentialMessages) {
    ReplayWindow window;
    EXPECT_TRUE(window.isValid(1));
    window.mark(1);
    EXPECT_TRUE(window.isValid(2));
    window.mark(2);
    EXPECT_TRUE(window.isValid(3));
}

TEST(ReplayWindow, RejectsDuplicate) {
    ReplayWindow window;
    EXPECT_TRUE(window.isValid(5));
    window.mark(5);
    EXPECT_FALSE(window.isValid(5));
}

TEST(ReplayWindow, RejectsOldSequenceOutsideWindow) {
    ReplayWindow window;
    // Advance to a high sequence number
    for (std::uint64_t seq = 1; seq <= 200; ++seq) {
        window.mark(seq);
    }
    // Old sequence number should now be rejected
    EXPECT_FALSE(window.isValid(1));
}

TEST(ReplayWindow, AcceptsOutOfOrderWithinWindow) {
    ReplayWindow window;
    window.mark(10);
    // Sequence 5 is within the default window of 64, should still be valid
    EXPECT_TRUE(window.isValid(5));
}

TEST(ReplayWindow, RejectsZeroSequence) {
    ReplayWindow window;
    EXPECT_FALSE(window.isValid(0));
}

}  // namespace p2p::tests
