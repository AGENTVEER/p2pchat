// ============================================================
// tests/unit/test_crypto.cpp
// GoogleTest suite for CryptoManager primitives
// ============================================================

#include <gtest/gtest.h>
#include "crypto/crypto_manager.hpp"

using namespace p2p;
using namespace p2p::crypto;

TEST(CryptoTest, Ed25519SignVerify) {
    CryptoManager crypto;
    auto identity = crypto.generate_identity();

    std::string msg = "Hello Distributed Peer-to-Peer World!";
    ByteSpan data(reinterpret_cast<const uint8_t*>(msg.data()), msg.size());

    auto sig = crypto.sign(data, identity.sec);
    EXPECT_TRUE(crypto.verify(data, sig, identity.pub));

    std::string tampered = "Tampered Message!";
    ByteSpan tampered_data(reinterpret_cast<const uint8_t*>(tampered.data()), tampered.size());
    EXPECT_FALSE(crypto.verify(tampered_data, sig, identity.pub));
}

TEST(CryptoTest, ECDHAndAESGCM) {
    CryptoManager crypto;
    auto alice_ephemeral = crypto.generate_ephemeral();
    auto bob_ephemeral   = crypto.generate_ephemeral();

    auto alice_nonce = crypto.random_bytes(24);
    auto bob_nonce   = crypto.random_bytes(24);

    auto alice_session = crypto.derive_session_keys(
        alice_ephemeral.sec, bob_ephemeral.pub, true, alice_nonce, bob_nonce);

    auto bob_session = crypto.derive_session_keys(
        bob_ephemeral.sec, alice_ephemeral.pub, false, alice_nonce, bob_nonce);

    std::string secret_msg = "Top secret P2P message content";
    ByteSpan pt(reinterpret_cast<const uint8_t*>(secret_msg.data()), secret_msg.size());

    // Alice encrypts for Bob
    auto enc = crypto.encrypt(pt, alice_session);

    // Bob decrypts Alice's ciphertext
    auto dec = crypto.decrypt(enc, bob_session);
    ASSERT_TRUE(dec.has_value());
    std::string decrypted(dec->begin(), dec->end());
    EXPECT_EQ(secret_msg, decrypted);
}
