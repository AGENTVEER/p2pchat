// tests/unit/test_chunk_bitfield.cpp

#include <gtest/gtest.h>
#include "p2p/domain/file_transfer/ChunkBitfield.hpp"

namespace p2p::tests {

TEST(ChunkBitfield, InitiallyNoneReceived) {
    ChunkBitfield bf{8};
    for (std::uint32_t i = 0; i < 8; ++i) {
        EXPECT_FALSE(bf.isReceived(i));
    }
    EXPECT_FALSE(bf.isComplete());
}

TEST(ChunkBitfield, MarkAndCheck) {
    ChunkBitfield bf{4};
    bf.markReceived(0);
    EXPECT_TRUE(bf.isReceived(0));
    EXPECT_FALSE(bf.isReceived(1));
}

TEST(ChunkBitfield, IsCompleteWhenAllSet) {
    ChunkBitfield bf{4};
    bf.markReceived(0);
    bf.markReceived(1);
    bf.markReceived(2);
    EXPECT_FALSE(bf.isComplete());
    bf.markReceived(3);
    EXPECT_TRUE(bf.isComplete());
}

TEST(ChunkBitfield, MissingChunks) {
    ChunkBitfield bf{5};
    bf.markReceived(0);
    bf.markReceived(2);
    bf.markReceived(4);
    auto missing = bf.missingChunks();
    ASSERT_EQ(missing.size(), 2u);
    EXPECT_EQ(missing[0], 1u);
    EXPECT_EQ(missing[1], 3u);
}

TEST(ChunkBitfield, ReceivedCount) {
    ChunkBitfield bf{10};
    bf.markReceived(3);
    bf.markReceived(7);
    EXPECT_EQ(bf.receivedCount(), 2u);
}

TEST(ChunkBitfield, IdempotentMark) {
    ChunkBitfield bf{4};
    bf.markReceived(1);
    bf.markReceived(1);
    EXPECT_EQ(bf.receivedCount(), 1u);
}

}  // namespace p2p::tests
