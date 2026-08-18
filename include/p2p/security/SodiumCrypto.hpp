#pragma once

#include "p2p/security/CryptoInterfaces.hpp"
#include "p2p/domain/identity/Identity.hpp"
#include "p2p/common/utilities/SecureMemory.hpp"
#include <sodium.h>
#include <stdexcept>

namespace p2p::security {

class SodiumInit {
public:
    static void ensureInitialized() {
        static const bool init = []() {
            if (sodium_init() < 0) {
                throw std::runtime_error("libsodium initialization failed!");
            }
            return true;
        }();
        (void)init;
    }
};

class SodiumSigner : public ISigner {
public:
    explicit SodiumSigner(const domain::KeyPair& keyPair) : keyPair_(keyPair) {
        SodiumInit::ensureInitialized();
    }

    std::array<uint8_t, 64> sign(std::span<const uint8_t> data) override {
        std::array<uint8_t, 64> signature{};
        unsigned long long sig_len = 0;
        
        // Build 64-byte Ed25519 secret key format: seed (32 bytes) + pubkey (32 bytes)
        uint8_t sk[crypto_sign_SECRETKEYBYTES];
        std::memcpy(sk, keyPair_.privateKey.data(), 32);
        std::memcpy(sk + 32, keyPair_.identity.publicKey.rawData(), 32);

        crypto_sign_detached(
            signature.data(),
            &sig_len,
            data.data(),
            data.size(),
            sk
        );
        common::SecureMemory::wipe(sk, sizeof(sk));
        return signature;
    }

    bool verify(std::span<const uint8_t> data,
                std::span<const uint8_t, 64> sig,
                const common::PublicKey& pubKey) override {
        return crypto_sign_verify_detached(
            sig.data(),
            data.data(),
            data.size(),
            pubKey.rawData()
        ) == 0;
    }

private:
    domain::KeyPair keyPair_;
};

class X25519KeyExchange : public IKeyExchange {
public:
    X25519KeyExchange() {
        SodiumInit::ensureInitialized();
        crypto_box_keypair(publicKey_.rawData(), privateKey_.data());
    }

    ~X25519KeyExchange() override {
        common::SecureMemory::wipe(privateKey_.data(), privateKey_.size());
    }

    std::array<uint8_t, 32> computeShared(const common::PublicKey& peerPub) override {
        std::array<uint8_t, 32> sharedSecret{};
        if (crypto_scalarmult(sharedSecret.data(), privateKey_.data(), peerPub.rawData()) != 0) {
            throw std::runtime_error("X25519 scalar multiplication failed");
        }
        return sharedSecret;
    }

    [[nodiscard]] common::PublicKey getPublicKey() const override {
        return publicKey_;
    }

private:
    common::PublicKey publicKey_{};
    std::array<uint8_t, 32> privateKey_{};
};

class HkdfKeyDerivation : public IKeyDerivation {
public:
    HkdfKeyDerivation() {
        SodiumInit::ensureInitialized();
    }

    SessionKey derive(std::span<const uint8_t, 32> sharedSecret, std::string_view info) override {
        SessionKey sessionKey{};
        
        // Derive 32-byte session key and 4-byte nonce prefix using crypto_kdf_blake2b
        uint8_t masterKey[crypto_kdf_KEYBYTES];
        std::memcpy(masterKey, sharedSecret.data(), sizeof(masterKey));

        // Subkey 1: Main cipher key
        crypto_kdf_derive_from_key(
            sessionKey.keyBytes.data(),
            sessionKey.keyBytes.size(),
            1,
            info.data(),
            masterKey
        );

        // Subkey 2: Nonce prefix
        crypto_kdf_derive_from_key(
            sessionKey.noncePrefix.data(),
            sessionKey.noncePrefix.size(),
            2,
            info.data(),
            masterKey
        );

        common::SecureMemory::wipe(masterKey, sizeof(masterKey));
        return sessionKey;
    }
};

class SodiumAeadCryptoProvider : public ICryptoProvider {
public:
    SodiumAeadCryptoProvider() {
        SodiumInit::ensureInitialized();
    }

    EncryptedPayload encrypt(std::span<const uint8_t, 32> key,
                            std::span<const uint8_t, 12> nonce,
                            std::span<const uint8_t> plaintext,
                            std::span<const uint8_t> aad) override {
        EncryptedPayload payload;
        payload.ciphertext.resize(plaintext.size());
        std::copy_n(nonce.begin(), 12, payload.nonce.begin());

        unsigned long long mac_len = 0;
        crypto_aead_chacha20poly1305_ietf_encrypt_detached(
            payload.ciphertext.data(),
            payload.authTag.data(),
            &mac_len,
            plaintext.data(),
            plaintext.size(),
            aad.data(),
            aad.size(),
            nullptr,
            payload.nonce.data(),
            key.data()
        );

        return payload;
    }

    common::Result<std::vector<uint8_t>> decrypt(
        std::span<const uint8_t, 32> key,
        std::span<const uint8_t, 12> nonce,
        std::span<const uint8_t> ciphertext,
        std::span<const uint8_t, 16> authTag,
        std::span<const uint8_t> aad) override {
        
        std::vector<uint8_t> plaintext(ciphertext.size());
        if (crypto_aead_chacha20poly1305_ietf_decrypt_detached(
                plaintext.data(),
                nullptr,
                ciphertext.data(),
                ciphertext.size(),
                authTag.data(),
                aad.data(),
                aad.size(),
                nonce.data(),
                key.data()) != 0) {
            return common::Error(common::ErrorCode::CryptoError, "AEAD decryption failed (invalid auth tag)");
        }
        return plaintext;
    }
};

} // namespace p2p::security
