#pragma once

// ============================================================
// crypto/crypto_manager.hpp
// All cryptographic operations:
//   - Ed25519 identity keys (sign/verify)
//   - X25519 ECDH key exchange (session keys)
//   - AES-256-GCM encrypt/decrypt
//   - Nonce generation + replay protection
//   - Forward-secrecy session management
// ============================================================

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "common/types.hpp"

namespace p2p::crypto {

// ── Key sizes ─────────────────────────────────────────────────
inline constexpr std::size_t ED25519_PUBKEY_SIZE  = 32;
inline constexpr std::size_t ED25519_SECKEY_SIZE  = 64;  // libsodium stores seed+pub
inline constexpr std::size_t ED25519_SIG_SIZE     = 64;
inline constexpr std::size_t X25519_PUBKEY_SIZE   = 32;
inline constexpr std::size_t X25519_SECKEY_SIZE   = 32;
inline constexpr std::size_t AES_KEY_SIZE         = 32;  // AES-256
inline constexpr std::size_t AES_NONCE_SIZE       = 12;  // GCM nonce
inline constexpr std::size_t POLY1305_TAG_SIZE    = 16;

using Ed25519PubKey  = std::array<uint8_t, ED25519_PUBKEY_SIZE>;
using Ed25519SecKey  = std::array<uint8_t, ED25519_SECKEY_SIZE>;
using Ed25519Sig     = std::array<uint8_t, ED25519_SIG_SIZE>;
using X25519PubKey   = std::array<uint8_t, X25519_PUBKEY_SIZE>;
using X25519SecKey   = std::array<uint8_t, X25519_SECKEY_SIZE>;
using AesKey         = std::array<uint8_t, AES_KEY_SIZE>;
using AesNonce       = std::array<uint8_t, AES_NONCE_SIZE>;

// ── Identity key pair ─────────────────────────────────────────
struct IdentityKeyPair {
    Ed25519PubKey pub;
    Ed25519SecKey sec;
};

// ── Ephemeral ECDH key pair ───────────────────────────────────
struct EphemeralKeyPair {
    X25519PubKey pub;
    X25519SecKey sec;
};

// ── Established session ───────────────────────────────────────
struct SessionKeys {
    AesKey  send_key;     // we encrypt with this
    AesKey  recv_key;     // we decrypt with this
    uint64_t session_id{0};
    uint64_t send_nonce_counter{0};   // monotonically increasing
    uint64_t recv_nonce_counter{0};
};

// ── Encrypted payload ─────────────────────────────────────────
struct EncryptedPayload {
    Bytes ciphertext;
    AesNonce nonce;
    // AES-GCM tag is appended to ciphertext by libsodium
};

// ============================================================
// CryptoManager — main façade
// ============================================================
class CryptoManager {
public:
    CryptoManager();
    ~CryptoManager();

    // ── Identity ──────────────────────────────────────────────

    // Generate a new identity key pair
    [[nodiscard]] IdentityKeyPair generate_identity() const;

    // Load from raw bytes (seed = 32 bytes)
    [[nodiscard]] IdentityKeyPair load_identity(ByteSpan seed) const;

    // Sign arbitrary data with identity key
    [[nodiscard]] Ed25519Sig sign(ByteSpan data, const Ed25519SecKey& sk) const;

    // Verify a signature
    [[nodiscard]] bool verify(ByteSpan data,
                              const Ed25519Sig& sig,
                              const Ed25519PubKey& pk) const noexcept;

    // ── ECDH ──────────────────────────────────────────────────

    // Generate ephemeral X25519 key pair
    [[nodiscard]] EphemeralKeyPair generate_ephemeral() const;

    // Derive session keys from ECDH shared secret + nonces
    // Direction: local is initiator if is_initiator == true
    [[nodiscard]] SessionKeys derive_session_keys(
        const X25519SecKey&  local_sec,
        const X25519PubKey&  remote_pub,
        bool                 is_initiator,
        ByteSpan             initiator_nonce,
        ByteSpan             responder_nonce) const;

    // ── AES-256-GCM ───────────────────────────────────────────

    // Encrypt. Returns ciphertext+tag, advances nonce counter.
    [[nodiscard]] EncryptedPayload encrypt(
        ByteSpan           plaintext,
        SessionKeys&       session,          // mutates send_nonce_counter
        ByteSpan           additional_data = {}) const;

    // Decrypt. Returns plaintext or nullopt on failure (bad tag/replay).
    [[nodiscard]] std::optional<Bytes> decrypt(
        const EncryptedPayload& payload,
        SessionKeys&            session,      // mutates recv_nonce_counter
        ByteSpan                additional_data = {}) const;

    // Raw encrypt/decrypt (no session state)
    [[nodiscard]] EncryptedPayload encrypt_raw(
        ByteSpan plaintext,
        const AesKey& key,
        ByteSpan additional_data = {}) const;

    [[nodiscard]] std::optional<Bytes> decrypt_raw(
        const EncryptedPayload& payload,
        const AesKey& key,
        ByteSpan additional_data = {}) const;

    // ── Hashing ───────────────────────────────────────────────
    [[nodiscard]] Bytes sha256(ByteSpan data) const;
    [[nodiscard]] Bytes sha512(ByteSpan data) const;
    [[nodiscard]] Bytes hmac_sha256(ByteSpan data, ByteSpan key) const;

    // ── Secure random ─────────────────────────────────────────
    [[nodiscard]] Bytes random_bytes(std::size_t n) const;
    [[nodiscard]] uint64_t random_uint64() const;

    // ── NodeId from identity pubkey ───────────────────────────
    [[nodiscard]] NodeId node_id_from_pubkey(const Ed25519PubKey& pk) const;

    // ── Key derivation (HKDF-SHA256) ──────────────────────────
    [[nodiscard]] Bytes hkdf(ByteSpan ikm,
                             ByteSpan salt,
                             ByteSpan info,
                             std::size_t output_len) const;

private:
    // Build a 12-byte nonce from a 64-bit counter
    AesNonce make_nonce(uint64_t counter) const noexcept;

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace p2p::crypto
