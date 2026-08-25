// tests/unit/test_kbucket.cpp

#include <gtest/gtest.h>
#include "p2p/application/dht/KBucket.hpp"
#include "p2p/application/dht/LruEvictionPolicy.hpp"

namespace p2p::tests {

static p2p::Contact makeContact(std::uint8_t id) {
    p2p::PeerId peerId{};
    peerId.value[0] = std::byte{id};
    return p2p::Contact{peerId, {}, p2p::Timestamp::now()};
}

TEST(KBucket, AddUpToK) {
    p2p::KBucket bucket;
    for (std::uint8_t i = 0; i < 20; ++i) {
        EXPECT_TRUE(bucket.addContact(makeContact(i)));
    }
    EXPECT_TRUE(bucket.isFull());
    EXPECT_EQ(bucket.size(), 20u);
}

TEST(KBucket, UpdatesExistingContact) {
    p2p::KBucket bucket;
    auto c = makeContact(1);
    EXPECT_TRUE(bucket.addContact(c));
    EXPECT_EQ(bucket.size(), 1u);
    // Add same node again — should update, not duplicate
    EXPECT_TRUE(bucket.addContact(c));
    EXPECT_EQ(bucket.size(), 1u);
}

TEST(KBucket, EvictsWithPolicy) {
    auto policy = std::make_shared<p2p::LruEvictionPolicy>();
    p2p::KBucket bucket{policy};

    for (std::uint8_t i = 0; i < 20; ++i) {
        EXPECT_TRUE(bucket.addContact(makeContact(i)));
    }
    EXPECT_TRUE(bucket.isFull());

    // Adding 21st should evict oldest via LRU
    EXPECT_TRUE(bucket.addContact(makeContact(100)));
    EXPECT_EQ(bucket.size(), 20u);
}

TEST(KBucket, RemoveContact) {
    p2p::KBucket bucket;
    bucket.addContact(makeContact(7));
    EXPECT_EQ(bucket.size(), 1u);

    p2p::PeerId id{};
    id.value[0] = std::byte{7};
    bucket.removeContact(id);
    EXPECT_EQ(bucket.size(), 0u);
}

TEST(KBucket, ListContacts) {
    p2p::KBucket bucket;
    for (std::uint8_t i = 0; i < 3; ++i) {
        bucket.addContact(makeContact(i));
    }
    auto contacts = bucket.contacts();
    EXPECT_EQ(contacts.size(), 3u);
}

}  // namespace p2p::tests
