// tests/persistence/test_sqlite_repositories.cpp

#include <gtest/gtest.h>
#include "p2p/infrastructure/persistence/DatabaseConnectionPool.hpp"
#include "p2p/infrastructure/persistence/SqliteMessageRepository.hpp"
#include "p2p/infrastructure/persistence/SqlitePeerRepository.hpp"
#include "p2p/infrastructure/persistence/SqliteConversationRepository.hpp"

#include <filesystem>

namespace p2p::tests {

class PersistenceTest : public ::testing::Test {
protected:
    void SetUp() override {
        dbPath_ = std::filesystem::temp_directory_path() / "p2p_test.db";
        if (std::filesystem::exists(dbPath_)) {
            std::filesystem::remove(dbPath_);
        }

        pool_ = std::make_shared<DatabaseConnectionPool>(dbPath_.string(), 4);
        ASSERT_TRUE(pool_->initialize().has_value());

        msgRepo_  = std::make_shared<SqliteMessageRepository>(pool_);
        peerRepo_ = std::make_shared<SqlitePeerRepository>(pool_);
        convRepo_ = std::make_shared<SqliteConversationRepository>(pool_);
    }

    void TearDown() override {
        pool_.reset();
        std::filesystem::remove(dbPath_);
    }

    std::filesystem::path                          dbPath_;
    std::shared_ptr<DatabaseConnectionPool>        pool_;
    std::shared_ptr<SqliteMessageRepository>       msgRepo_;
    std::shared_ptr<SqlitePeerRepository>          peerRepo_;
    std::shared_ptr<SqliteConversationRepository>  convRepo_;
};

TEST_F(PersistenceTest, SaveAndLoadPeer) {
    PeerRecord peer;
    peer.peerId = PeerId{};
    peer.peerId.value[0] = std::byte{0x42};
    peer.lastSeen = Timestamp::now();
    peer.endpoints.push_back(PeerEndpoint{"127.0.0.1", 7777, Transport::TCP});

    ASSERT_TRUE(peerRepo_->save(peer).has_value());

    auto loaded = peerRepo_->getById(peer.peerId);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->peerId, peer.peerId);
    ASSERT_FALSE(loaded->endpoints.empty());
    EXPECT_EQ(loaded->endpoints[0].address, "127.0.0.1");
    EXPECT_EQ(loaded->endpoints[0].port, 7777u);
}

TEST_F(PersistenceTest, SaveAndLoadMessage) {
    ConversationId convId = ConversationId::generate();

    Message msg;
    msg.messageId = MessageId::generate();
    msg.conversationId = convId;
    msg.content.text = "Hello, world!";
    msg.timestamp = Timestamp::now();
    msg.sender.value[0] = std::byte{0x01};

    ASSERT_TRUE(msgRepo_->save(msg).has_value());

    auto loaded = msgRepo_->getById(msg.messageId);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->messageId, msg.messageId);
    EXPECT_EQ(loaded->content.text, "Hello, world!");
}

TEST_F(PersistenceTest, ListMessagesInConversation) {
    ConversationId convId = ConversationId::generate();

    for (int i = 0; i < 5; ++i) {
        Message msg;
        msg.messageId = MessageId::generate();
        msg.conversationId = convId;
        msg.content.text = "Message " + std::to_string(i);
        msg.timestamp = Timestamp{Timestamp::now().epochMs + i};
        msg.sender.value[0] = std::byte{0x01};
        ASSERT_TRUE(msgRepo_->save(msg).has_value());
    }

    auto msgs = msgRepo_->listByConversation(convId, 10);
    ASSERT_TRUE(msgs.has_value());
    EXPECT_EQ(msgs->size(), 5u);
}

TEST_F(PersistenceTest, DeletePeer) {
    PeerRecord peer;
    peer.peerId.value[0] = std::byte{0xAA};
    peer.lastSeen = Timestamp::now();
    ASSERT_TRUE(peerRepo_->save(peer).has_value());

    auto del = peerRepo_->deleteById(peer.peerId);
    ASSERT_TRUE(del.has_value());

    auto loaded = peerRepo_->getById(peer.peerId);
    EXPECT_FALSE(loaded.has_value());
}

}  // namespace p2p::tests
