# ADR-005: XChaCha20-Poly1305 as AEAD Primitive

**Status:** Accepted  
**Date:** 2024-01-05

## Context

AES-GCM requires hardware AES-NI for constant-time guarantees. The project targets cross-platform deployment including ARM and older x86 systems without AES acceleration. A software-fallback AES-GCM implementation is timing-attack vulnerable.

## Decision

Use **XChaCha20-Poly1305** as the sole AEAD cipher for all session encryption:

- libsodium API: `crypto_aead_xchacha20poly1305_ietf_encrypt` / `_decrypt`
- 24-byte nonces allow random nonce generation without collision risk
- Nonces are derived from the 64-bit monotonic send sequence counter (first 8 bytes = counter LE, remaining 16 bytes = session salt) to prevent nonce reuse
- The auth tag is 16 bytes (128-bit Poly1305)

## Consequences

- Constant-time on all supported platforms (software ChaCha20 is branch-free)
- Wider nonce space eliminates nonce-reuse risk versus 12-byte AES-GCM nonces
- Not hardware-accelerated on AES-NI platforms (acceptable trade-off for portability)
- Group messages use `crypto_secretbox_easy` (XSalsa20-Poly1305) with a 24-byte random nonce

## References

- [libsodium AEAD documentation](https://doc.libsodium.org/secret-key_cryptography/aead)
- [RFC 8439 - ChaCha20 and Poly1305](https://www.rfc-editor.org/rfc/rfc8439)
