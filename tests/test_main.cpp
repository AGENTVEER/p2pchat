#include <gtest/gtest.h>
#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/common/utilities/ChunkBitfield.hpp"
#include "p2p/domain/file_transfer/FileTransfer.hpp"
#include "p2p/networking/connection/Connection.hpp"
#include "p2p/security/SodiumCrypto.hpp"
#include "p2p/security/Session.hpp"
#include "p2p/persistence/database/DatabaseConnectionPool.hpp"
#include "p2p/persistence/sqlite/SqliteRepositories.hpp"

// 1. Bitfield Tests
TEST(BitfieldTest, BasicBitfieldOperations) {
    p2p::common::ChunkBitfield bf(100);
    EXPECT_EQ(bf.countReceived(), 0);
    EXPECT_FALSE(bf.isComplete());

    bf.markReceived(0);
    bf.markReceived(50);
    bf.markReceived(99);

    EXPECT_TRUE(bf.isReceived(0));
    EXPECT_TRUE(bf.isReceived(50));
    EXPECT_TRUE(bf.isReceived(99));
    EXPECT_FALSE(bf.isReceived(1));
    EXPECT_EQ(bf.countReceived(), 3);

    auto serialized = bf.serialize();
    p2p::common::ChunkBitfield bf2;
    bf2.deserialize(serialized, 100);
    EXPECT_TRUE(bf2.isReceived(0));
    EXPECT_TRUE(bf2.isReceived(50));
    EXPECT_TRUE(bf2.isReceived(99));
    EXPECT_EQ(bf2.countReceived(), 3);
}

// 2. Cryptographic Session Tests
TEST(CryptoTest, SodiumAeadEncryptionAndDecryption) {
    p2p::security::SodiumInit::ensureInitialized();
    p2p::security::SodiumAeadCryptoProvider provider;

    std::array<uint8_t, 32> key{};
    std::array<uint8_t, 12> nonce{};
    randombytes_buf(key.data(), 32);
    randombytes_buf(nonce.data(), 12);

    std::string msg = "Hello, P2P Encrypted World!";
    std::span<const uint8_t> plain(reinterpret_cast<const uint8_t*>(msg.data()), msg.size());

    auto enc = provider.encrypt(key, nonce, plain, {});
    EXPECT_FALSE(enc.ciphertext.empty());

    auto decRes = provider.decrypt(key, nonce, enc.ciphertext, enc.authTag, {});
    ASSERT_TRUE(decRes.isOk());
    
    std::string decrypted(decRes.value().begin(), decRes.value().end());
    EXPECT_EQ(msg, decrypted);
}

TEST(CryptoTest, ReplayWindowRejectsDuplicatesAndOldPackets) {
    p2p::security::ReplayWindow window;

    EXPECT_TRUE(window.accept(0));
    window.advance(0);

    EXPECT_TRUE(window.accept(5));
    window.advance(5);

    EXPECT_TRUE(window.accept(4));
    window.advance(4);

    // Duplicate check
    EXPECT_FALSE(window.accept(4));
    EXPECT_FALSE(window.accept(5));

    // Fast forward window
    window.advance(100);
    // Old packet outside 64-bit window
    EXPECT_FALSE(window.accept(5));
}

// 3. State Machine Tests
TEST(StateMachineTest, ConnectionStateMachineTransitions) {
    p2p::networking::ConnectionStateMachine sm;
    EXPECT_EQ(sm.state(), p2p::common::ConnectionState::Disconnected);

    EXPECT_TRUE(sm.transition(p2p::common::ConnectionEvent::ConnectRequested).isOk());
    EXPECT_EQ(sm.state(), p2p::common::ConnectionState::Connecting);

    EXPECT_TRUE(sm.transition(p2p::common::ConnectionEvent::IceEstablished).isOk());
    EXPECT_EQ(sm.state(), p2p::common::ConnectionState::Handshaking);

    EXPECT_TRUE(sm.transition(p2p::common::ConnectionEvent::HandshakeComplete).isOk());
    EXPECT_EQ(sm.state(), p2p::common::ConnectionState::Connected);
    EXPECT_TRUE(sm.canSend());

    EXPECT_TRUE(sm.transition(p2p::common::ConnectionEvent::CloseRequested).isOk());
    EXPECT_EQ(sm.state(), p2p::common::ConnectionState::Disconnected);
}

// 4. Persistence Tests
TEST(PersistenceTest, SQLiteRepositoriesMemoryDatabase) {
    auto pool = p2p::persistence::DatabaseConnectionPool::create(":memory:", 1);
    ASSERT_TRUE(pool->applySchema().isOk());

    // Profile repo
    p2p::persistence::SqliteProfileRepository profileRepo(pool);
    p2p::domain::IdentityProfile prof{"Alice"};
    EXPECT_TRUE(profileRepo.save(prof).isOk());

    auto loadRes = profileRepo.load();
    ASSERT_TRUE(loadRes.isOk());
    EXPECT_EQ(loadRes.value().alias, "Alice");

    // Message repo & per-peer status
    p2p::persistence::SqliteMessageRepository msgRepo(pool);
    p2p::domain::Message msg;
    randombytes_buf(msg.messageId.rawData(), 16);
    randombytes_buf(msg.conversationId.rawData(), 16);
    randombytes_buf(msg.sender.rawData(), 20);
    msg.content.text = "Testing SQLite storage";
    msg.timestamp = p2p::common::Timestamp::now();

    EXPECT_TRUE(msgRepo.save(msg).isOk());
    auto fetchRes = msgRepo.getById(msg.messageId);
    ASSERT_TRUE(fetchRes.isOk());
    EXPECT_EQ(fetchRes.value().content.text, "Testing SQLite storage");

    p2p::common::PeerId peerA;
    randombytes_buf(peerA.rawData(), 20);
    EXPECT_TRUE(msgRepo.updateStatus(msg.messageId, peerA, p2p::common::DeliveryState::Delivered).isOk());
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
