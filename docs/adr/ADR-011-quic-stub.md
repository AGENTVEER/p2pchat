# ADR-011: QUIC Transport Stub Backed by TCP Socket

**Status:** Accepted  
**Date:** 2024-01-11

## Context

True QUIC requires either a custom UDP-based QUIC implementation (e.g., quiche/ngtcp2) or a system library. Integrating these via vcpkg for cross-platform builds adds significant complexity and build time. However, the architecture needs a QUIC transport slot in the type system for future integration.

## Decision

`QuicTransport` and `QuicServerTransport` are **stub adapters backed by a TCP socket**. They satisfy the `ITransport` and `IServerTransport` port interfaces identically to the TCP adapters. The `Transport::QUIC` enum value is preserved in the type system.

Real QUIC integration can be added by replacing the TCP socket with an `ngtcp2` or `quiche` session in the same class, without changing any interface or higher-level code.

## Consequences

- The `TransportFactory` correctly dispatches `Transport::QUIC` to `QuicTransport`
- All connection and ICE code can reference `Transport::QUIC` without compilation errors
- Actual QUIC multiplexing and 0-RTT benefits are **not available** until the stub is replaced
- A `// TODO(QUIC)` comment is placed at the top of `QuicTransport.hpp` and `.cpp`

## Future Work

Replace the `boost::asio::ip::tcp::socket` in `QuicTransport` with an `ngtcp2` QUIC session when a vcpkg port becomes available and stable.
