# ADR-001: Hexagonal Architecture (Ports & Adapters)

**Status:** Accepted  
**Date:** 2024-01-01

## Context

The application must be independently testable at every layer without requiring real network connections, a live database, or a running libsodium context.

## Decision

Adopt Hexagonal Architecture (Ports & Adapters):

- The **domain** layer (`include/p2p/domain/`) contains pure business logic and defines all **port interfaces** (e.g., `ITransport`, `IMessageRepository`, `ICryptoProvider`).
- The **infrastructure** layer (`src/p2p/infrastructure/`) contains concrete **adapter implementations** (e.g., `TcpTransport`, `SqliteMessageRepository`, `SodiumCryptoProvider`).
- The **application** layer (`src/p2p/application/`) orchestrates domain objects and delegates to ports.
- The **composition root** (`NodeBuilder`) wires adapters into ports at startup.

## Consequences

- Domain code has **zero external dependencies** (no boost, no sodium, no sqlite).
- Every port can be replaced by a test double in unit tests.
- Build graph is acyclic; circular dependencies become compile errors.
