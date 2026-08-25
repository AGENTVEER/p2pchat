// tests/security/test_sodium_crypto.cpp

#include <gtest/gtest.h>
#include "p2p/infrastructure/crypto/SodiumCryptoProvider.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyExchange.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyDerivation.hpp"
#include "p2p/infrastructure/crypto/SodiumSigner.hpp"

#include <sodium.h>
#include <cstring>

namespace p2p::tests {

class SodiumTest : public ::testing::Test {
protected:
    void SetUp() override {
        ASSERT_GE(sodium_init(), 0);
    }
};

TEST_F(SodiumTest, AEADEncryptDecrypt) {
    SodiumCryptoProvider provider;

    SessionKey key;
    randombytes_buf(key.keyBytes.data(), key.keyBytes.size());

    std::vector<std::byte> plaintext = {
        std::byte{'H'}, std::byte{'e'}, std::byte{'l'},
        std::byte{'l'}, std::byte{'o'}
    };

    SendCryptoState sendState;
    sendState.key = key;

    auto encRes = provider.encrypt(plaintext, sendState);
    ASSERT_TRUE(encRes.has_value());

    ReceiveCryptoState recvState;
    recvState.key = key;

    auto decRes = provider.decrypt(*encRes, recvState);
    ASSERT_TRUE(decRes.has_value());
    EXPECT_EQ(*decRes, plaintext);
}

TEST_F(SodiumTest, AEADRejectsModifiedCiphertext) {
    SodiumCryptoProvider provider;
    SessionKey key;
    randombytes_buf(key.keyBytes.data(), key.keyBytes.size());

    std::vector<std::byte> plaintext(32, std::byte{0xAB});

    SendCryptoState sendState;
    sendState.key = key;

    auto encRes = provider.encrypt(plaintext, sendState);
    ASSERT_TRUE(encRes.has_value());

    // Tamper with ciphertext
    if (!encRes->ciphertext.empty()) {
        encRes->ciphertext[0] ^= std::byte{0xFF};
    }

    ReceiveCryptoState recvState;
    recvState.key = key;

    auto decRes = provider.decrypt(*encRes, recvState);
    EXPECT_FALSE(decRes.has_value());
}

TEST_F(SodiumTest, Ed25519SignAndVerify) {
    SodiumSigner signer;

    std::array<unsigned char, crypto_sign_PUBLICKEYBYTES> pk{};
    std::array<std::byte, 64> sk{};
    crypto_sign_keypair(pk.data(), reinterpret_cast<unsigned char*>(sk.data()));

    PublicKey pubKey;
    std::memcpy(pubKey.value.data(), pk.data(), 32);

    std::vector<std::byte> message = {std::byte{1}, std::byte{2}, std::byte{3}};

    auto sigRes = signer.sign(message, sk);
    ASSERT_TRUE(sigRes.has_value());

    EXPECT_TRUE(signer.verify(message, *sigRes, pubKey));

    // Tamper with message
    message[0] ^= std::byte{0xFF};
    EXPECT_FALSE(signer.verify(message, *sigRes, pubKey));
}

TEST_F(SodiumTest, X25519KeyExchange) {
    SodiumKeyExchange kx;

    auto aliceKP = kx.generateEphemeralKeyPair();
    auto bobKP   = kx.generateEphemeralKeyPair();

    ASSERT_TRUE(aliceKP.has_value());
    ASSERT_TRUE(bobKP.has_value());

    auto aliceShared = kx.computeSharedSecret(aliceKP->privateKey, bobKP->publicKey);
    auto bobShared   = kx.computeSharedSecret(bobKP->privateKey, aliceKP->publicKey);

    ASSERT_TRUE(aliceShared.has_value());
    ASSERT_TRUE(bobShared.has_value());

    EXPECT_EQ(*aliceShared, *bobShared);
}

TEST_F(SodiumTest, KeyDerivationDeterministic) {
    SodiumKeyDerivation kd;

    std::array<std::byte, 32> sharedSecret{};
    randombytes_buf(sharedSecret.data(), 32);

    auto key1 = kd.deriveKey(sharedSecret, "context_label_1");
    auto key2 = kd.deriveKey(sharedSecret, "context_label_1");

    ASSERT_TRUE(key1.has_value());
    ASSERT_TRUE(key2.has_value());
    EXPECT_EQ(*key1, *key2);

    auto key3 = kd.deriveKey(sharedSecret, "context_label_2");
    ASSERT_TRUE(key3.has_value());
    EXPECT_NE(*key1, *key3);
}

}  // namespace p2p::tests
