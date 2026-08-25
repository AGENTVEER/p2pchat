// tests/protocol/test_binary_frame_codec.cpp

#include <gtest/gtest.h>
#include "p2p/infrastructure/serialization/BinaryFrameCodec.hpp"
#include "p2p/domain/protocol/Frame.hpp"

namespace p2p::tests {

TEST(BinaryFrameCodec, RoundTripEmptyPayload) {
    BinaryFrameCodec codec;

    Frame f;
    f.header.type = MessageType::PING;
    f.payload = {};

    auto encoded = codec.encode(f);
    ASSERT_TRUE(encoded.has_value());
    EXPECT_FALSE(encoded->empty());

    auto decoded = codec.decode(*encoded);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->header.type, MessageType::PING);
    EXPECT_TRUE(decoded->payload.empty());
}

TEST(BinaryFrameCodec, RoundTripWithPayload) {
    BinaryFrameCodec codec;

    std::string text = "Hello, P2P!";
    Frame f;
    f.header.type = MessageType::CHAT;
    f.payload.assign(
        reinterpret_cast<const std::byte*>(text.data()),
        reinterpret_cast<const std::byte*>(text.data() + text.size())
    );

    auto encoded = codec.encode(f);
    ASSERT_TRUE(encoded.has_value());

    auto decoded = codec.decode(*encoded);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->header.type, MessageType::CHAT);
    ASSERT_EQ(decoded->payload.size(), text.size());

    std::string got(
        reinterpret_cast<const char*>(decoded->payload.data()),
        decoded->payload.size()
    );
    EXPECT_EQ(got, text);
}

TEST(BinaryFrameCodec, RejectsTruncatedFrame) {
    BinaryFrameCodec codec;

    Frame f;
    f.header.type = MessageType::PONG;
    f.payload = {std::byte{0xAB}, std::byte{0xCD}};

    auto encoded = codec.encode(f);
    ASSERT_TRUE(encoded.has_value());

    // Truncate by 5 bytes
    if (encoded->size() > 5) {
        encoded->resize(encoded->size() - 5);
    }

    auto decoded = codec.decode(*encoded);
    EXPECT_FALSE(decoded.has_value());
}

TEST(BinaryFrameCodec, RejectsCorruptedCRC) {
    BinaryFrameCodec codec;

    Frame f;
    f.header.type = MessageType::ACK;
    f.payload = {std::byte{1}, std::byte{2}};

    auto encoded = codec.encode(f);
    ASSERT_TRUE(encoded.has_value());

    // Flip a byte in the middle to corrupt CRC
    if (encoded->size() > 10) {
        (*encoded)[5] ^= std::byte{0xFF};
    }

    auto decoded = codec.decode(*encoded);
    EXPECT_FALSE(decoded.has_value());
}

}  // namespace p2p::tests
