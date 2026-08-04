// ============================================================
// crypto/crypto_manager.cpp
// All cryptographic operations using libsodium + OpenSSL
//
// libsodium is used for:
//   - randombytes  (secure RNG)
//   - Ed25519      (identity sign/verify)
//   - X25519       (ECDH)
//   - crypto_aead_aes256gcm (AES-256-GCM)
//   - crypto_generichash    (BLAKE2b for hashing/NodeId)
//
// OpenSSL is used for:
//   - HKDF-SHA256 (key derivation)
//   - HMAC-SHA256
//   - SHA-256 / SHA-512 (file hashing)
// ============================================================

#include "crypto/crypto_manager.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#include <sodium.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/kdf.h>
#include <openssl/sha.h>
#include <openssl/err.h>

namespace p2p::crypto {

// ── Pimpl struct ──────────────────────────────────────────────
struct CryptoManager::Impl {
    // Nothing to store — all libsodium functions are stateless.
    // The Impl exists as a future extension point.
};

// ── ctor / dtor ───────────────────────────────────────────────

CryptoManager::CryptoManager() : impl_(std::make_unique<Impl>()) {
    if (sodium_init() < 0) {
        throw std::runtime_error("CryptoManager: sodium_init() failed");
    }
    // Verify AES-NI is available (AES-256-GCM is faster with HW accel)
    if (!crypto_aead_aes256gcm_is_available()) {
        // AES-GCM still works in software — just warn
        // Real production code would log a warning here
    }
}

CryptoManager::~CryptoManager() = default;

// ── Identity ──────────────────────────────────────────────────

IdentityKeyPair CryptoManager::generate_identity() const {
    IdentityKeyPair kp;
    static_assert(sizeof(kp.pub) == crypto_sign_PUBLICKEYBYTES);
    static_assert(sizeof(kp.sec) == crypto_sign_SECRETKEYBYTES);

    crypto_sign_keypair(kp.pub.data(), kp.sec.data());
    return kp;
}

IdentityKeyPair CryptoManager::load_identity(ByteSpan seed) const {
    if (seed.size() != crypto_sign_SEEDBYTES) {
        throw std::invalid_argument("load_identity: seed must be 32 bytes");
    }
    IdentityKeyPair kp;
    crypto_sign_seed_keypair(kp.pub.data(), kp.sec.data(), seed.data());
    return kp;
}

Ed25519Sig CryptoManager::sign(ByteSpan data, const Ed25519SecKey& sk) const {
    Ed25519Sig sig;
    unsigned long long sig_len = 0;
    if (crypto_sign_detached(sig.data(), &sig_len,
                             data.data(), data.size(),
                             sk.data()) != 0) {
        throw std::runtime_error("CryptoManager::sign failed");
    }
    return sig;
}

bool CryptoManager::verify(ByteSpan data,
                            const Ed25519Sig& sig,
                            const Ed25519PubKey& pk) const noexcept {
    return crypto_sign_verify_detached(sig.data(),
                                       data.data(), data.size(),
                                       pk.data()) == 0;
}

// ── ECDH ──────────────────────────────────────────────────────

EphemeralKeyPair CryptoManager::generate_ephemeral() const {
    EphemeralKeyPair kp;
    static_assert(sizeof(kp.pub) == crypto_kx_PUBLICKEYBYTES);
    static_assert(sizeof(kp.sec) == crypto_kx_SECRETKEYBYTES);
    crypto_kx_keypair(kp.pub.data(), kp.sec.data());
    return kp;
}

SessionKeys CryptoManager::derive_session_keys(
    const X25519SecKey&  local_sec,
    const X25519PubKey&  remote_pub,
    bool                 is_initiator,
    ByteSpan             initiator_nonce,
    ByteSpan             responder_nonce) const
{
    // Compute raw ECDH shared secret via crypto_scalarmult
    std::array<uint8_t, crypto_scalarmult_BYTES> shared{};
    if (crypto_scalarmult(shared.data(), local_sec.data(), remote_pub.data()) != 0) {
        throw std::runtime_error("derive_session_keys: crypto_scalarmult failed");
    }

    // HKDF input: shared_secret || initiator_nonce || responder_nonce
    Bytes ikm(shared.begin(), shared.end());
    ikm.insert(ikm.end(), initiator_nonce.begin(), initiator_nonce.end());
    ikm.insert(ikm.end(), responder_nonce.begin(), responder_nonce.end());

    // Derive 64 bytes: first 32 = initiator→responder key,
    //                  next  32 = responder→initiator key
    Bytes salt(32, 0); // zero salt
    Bytes info = { 'p', '2', 'p', 's', 'e', 's', 's' };
    Bytes derived = hkdf(ikm, salt, info, 64);

    SessionKeys sk;
    if (is_initiator) {
        std::copy_n(derived.begin(),      32, sk.send_key.begin());
        std::copy_n(derived.begin() + 32, 32, sk.recv_key.begin());
    } else {
        std::copy_n(derived.begin(),      32, sk.recv_key.begin());
        std::copy_n(derived.begin() + 32, 32, sk.send_key.begin());
    }

    // Derive session_id from hash of shared secret
    Bytes id_material(shared.begin(), shared.end());
    Bytes id_hash = sha256(id_material);
    std::memcpy(&sk.session_id, id_hash.data(), sizeof(sk.session_id));

    sodium_memzero(shared.data(), shared.size());
    sodium_memzero(ikm.data(), ikm.size());
    sodium_memzero(derived.data(), derived.size());

    return sk;
}

// ── AES-256-GCM ───────────────────────────────────────────────

AesNonce CryptoManager::make_nonce(uint64_t counter) const noexcept {
    AesNonce n{};
    // XSalsa20-style: high 4 bytes = 0, low 8 bytes = counter (little-endian)
    for (int i = 0; i < 8; ++i) {
        n[static_cast<std::size_t>(4 + i)] = static_cast<uint8_t>(counter >> (8 * i));
    }
    return n;
}

EncryptedPayload CryptoManager::encrypt(ByteSpan plaintext,
                                         SessionKeys& session,
                                         ByteSpan additional_data) const
{
    AesNonce nonce = make_nonce(++session.send_nonce_counter);

    Bytes ciphertext(plaintext.size() + crypto_aead_aes256gcm_ABYTES);
    unsigned long long ct_len = 0;

    if (crypto_aead_aes256gcm_encrypt(
            ciphertext.data(), &ct_len,
            plaintext.data(), plaintext.size(),
            additional_data.empty() ? nullptr : additional_data.data(),
            additional_data.size(),
            nullptr,   // nsec (unused)
            nonce.data(),
            session.send_key.data()) != 0)
    {
        throw std::runtime_error("CryptoManager::encrypt failed");
    }
    ciphertext.resize(ct_len);
    return { std::move(ciphertext), nonce };
}

std::optional<Bytes> CryptoManager::decrypt(const EncryptedPayload& payload,
                                              SessionKeys& session,
                                              ByteSpan additional_data) const
{
    // Replay protection: nonce counter must match expected
    uint64_t expected_nonce = session.recv_nonce_counter + 1;
    AesNonce expected = make_nonce(expected_nonce);

    if (payload.nonce != expected) {
        // Out-of-order or replayed — reject
        return std::nullopt;
    }

    Bytes plaintext(payload.ciphertext.size());
    unsigned long long pt_len = 0;

    int ret = crypto_aead_aes256gcm_decrypt(
        plaintext.data(), &pt_len,
        nullptr,  // nsec
        payload.ciphertext.data(), payload.ciphertext.size(),
        additional_data.empty() ? nullptr : additional_data.data(),
        additional_data.size(),
        payload.nonce.data(),
        session.recv_key.data());

    if (ret != 0) return std::nullopt;  // authentication failed

    ++session.recv_nonce_counter;
    plaintext.resize(pt_len);
    return plaintext;
}

EncryptedPayload CryptoManager::encrypt_raw(ByteSpan plaintext,
                                              const AesKey& key,
                                              ByteSpan additional_data) const
{
    // Random nonce for raw encrypt
    AesNonce nonce{};
    randombytes_buf(nonce.data(), nonce.size());

    Bytes ciphertext(plaintext.size() + crypto_aead_aes256gcm_ABYTES);
    unsigned long long ct_len = 0;

    if (crypto_aead_aes256gcm_encrypt(
            ciphertext.data(), &ct_len,
            plaintext.data(), plaintext.size(),
            additional_data.empty() ? nullptr : additional_data.data(),
            additional_data.size(),
            nullptr, nonce.data(), key.data()) != 0)
    {
        throw std::runtime_error("CryptoManager::encrypt_raw failed");
    }
    ciphertext.resize(ct_len);
    return { std::move(ciphertext), nonce };
}

std::optional<Bytes> CryptoManager::decrypt_raw(const EncryptedPayload& payload,
                                                  const AesKey& key,
                                                  ByteSpan additional_data) const
{
    Bytes plaintext(payload.ciphertext.size());
    unsigned long long pt_len = 0;

    int ret = crypto_aead_aes256gcm_decrypt(
        plaintext.data(), &pt_len,
        nullptr,
        payload.ciphertext.data(), payload.ciphertext.size(),
        additional_data.empty() ? nullptr : additional_data.data(),
        additional_data.size(),
        payload.nonce.data(),
        key.data());

    if (ret != 0) return std::nullopt;
    plaintext.resize(pt_len);
    return plaintext;
}

// ── Hashing ───────────────────────────────────────────────────

Bytes CryptoManager::sha256(ByteSpan data) const {
    Bytes digest(SHA256_DIGEST_LENGTH);
    if (!SHA256(data.data(), data.size(), digest.data())) {
        throw std::runtime_error("SHA256 failed");
    }
    return digest;
}

Bytes CryptoManager::sha512(ByteSpan data) const {
    Bytes digest(SHA512_DIGEST_LENGTH);
    if (!SHA512(data.data(), data.size(), digest.data())) {
        throw std::runtime_error("SHA512 failed");
    }
    return digest;
}

Bytes CryptoManager::hmac_sha256(ByteSpan data, ByteSpan key) const {
    unsigned int len = 0;
    Bytes result(EVP_MAX_MD_SIZE);
    if (!HMAC(EVP_sha256(),
              key.data(), static_cast<int>(key.size()),
              data.data(), data.size(),
              result.data(), &len)) {
        throw std::runtime_error("HMAC-SHA256 failed");
    }
    result.resize(len);
    return result;
}

// ── Secure random ─────────────────────────────────────────────

Bytes CryptoManager::random_bytes(std::size_t n) const {
    Bytes buf(n);
    randombytes_buf(buf.data(), n);
    return buf;
}

uint64_t CryptoManager::random_uint64() const {
    uint64_t v = 0;
    randombytes_buf(&v, sizeof(v));
    return v;
}

// ── NodeId from pubkey ────────────────────────────────────────

NodeId CryptoManager::node_id_from_pubkey(const Ed25519PubKey& pk) const {
    // Hash the 32-byte pubkey with BLAKE2b to get 20-byte NodeId
    Bytes hash(NodeId::SIZE);
    crypto_generichash(hash.data(), NodeId::SIZE,
                       pk.data(), pk.size(),
                       nullptr, 0);
    return NodeId::from_bytes(hash);
}

// ── HKDF ─────────────────────────────────────────────────────

Bytes CryptoManager::hkdf(ByteSpan ikm,
                            ByteSpan salt,
                            ByteSpan info,
                            std::size_t output_len) const
{
    // OpenSSL EVP_KDF HKDF
    EVP_KDF* kdf = EVP_KDF_fetch(nullptr, "HKDF", nullptr);
    if (!kdf) throw std::runtime_error("HKDF: EVP_KDF_fetch failed");

    EVP_KDF_CTX* ctx = EVP_KDF_CTX_new(kdf);
    EVP_KDF_free(kdf);
    if (!ctx) throw std::runtime_error("HKDF: EVP_KDF_CTX_new failed");

    OSSL_PARAM params[5];
    int digest_id = EVP_MD_type(EVP_sha256());
    params[0] = OSSL_PARAM_construct_int("digest", &digest_id);
    params[1] = OSSL_PARAM_construct_octet_string("key",
                    const_cast<uint8_t*>(ikm.data()), ikm.size());
    params[2] = OSSL_PARAM_construct_octet_string("salt",
                    const_cast<uint8_t*>(salt.empty() ? nullptr : salt.data()),
                    salt.size());
    params[3] = OSSL_PARAM_construct_octet_string("info",
                    const_cast<uint8_t*>(info.empty() ? nullptr : info.data()),
                    info.size());
    params[4] = OSSL_PARAM_construct_end();

    Bytes out(output_len);
    int rc = EVP_KDF_derive(ctx, out.data(), output_len, params);
    EVP_KDF_CTX_free(ctx);

    if (rc <= 0) throw std::runtime_error("HKDF derivation failed");
    return out;
}

} // namespace p2p::crypto
