#pragma once

// src/p2p/infrastructure/networking/connection/ConnectionPool.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/infrastructure/networking/connection/Connection.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>

namespace p2p {

/// Thread-safe active connection pool: mutex protects the PeerId -> Connection map.
class ConnectionPool {
public:
    explicit ConnectionPool(std::uint32_t maxConnections = 1000) noexcept
        : maxConnections_{maxConnections} {}
    ~ConnectionPool();

    ConnectionPool(const ConnectionPool&) = delete;
    ConnectionPool& operator=(const ConnectionPool&) = delete;

    [[nodiscard]] Result<void> add(const PeerId& peerId, std::unique_ptr<Connection> conn);
    [[nodiscard]] Result<std::shared_ptr<Connection>> get(const PeerId& peerId) const;
    void remove(const PeerId& peerId);
    void clear();
    void evict();
    [[nodiscard]] std::uint32_t activeCount() const;
    [[nodiscard]] bool contains(const PeerId& peerId) const;

private:
    mutable std::mutex                             mutex_;
    std::map<PeerId, std::shared_ptr<Connection>> connections_;
    std::uint32_t                                  maxConnections_{1000};
};

}  // namespace p2p
