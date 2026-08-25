// src/p2p/infrastructure/networking/connection/ConnectionPool.cpp

#include "p2p/infrastructure/networking/connection/ConnectionPool.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

ConnectionPool::~ConnectionPool() {
    clear();
}

Result<void> ConnectionPool::add(const PeerId& peerId, std::unique_ptr<Connection> conn) {
    std::lock_guard lock(mutex_);
    if (connections_.size() >= maxConnections_) {
        return std::unexpected(Error::make(ErrorCode::ResourceExhausted, "Max connections limit reached"));
    }

    connections_[peerId] = std::shared_ptr<Connection>(std::move(conn));
    return {};
}

Result<std::shared_ptr<Connection>> ConnectionPool::get(const PeerId& peerId) const {
    std::lock_guard lock(mutex_);
    auto it = connections_.find(peerId);
    if (it == connections_.end()) {
        return std::unexpected(Error::make(ErrorCode::NotFound, "No connection to peer: " + peerId.toHex()));
    }
    return it->second;
}

void ConnectionPool::remove(const PeerId& peerId) {
    std::shared_ptr<Connection> conn;
    {
        std::lock_guard lock(mutex_);
        auto it = connections_.find(peerId);
        if (it != connections_.end()) {
            conn = it->second;
            connections_.erase(it);
        }
    }
    if (conn) conn->close();
}

void ConnectionPool::clear() {
    std::map<PeerId, std::shared_ptr<Connection>> copy;
    {
        std::lock_guard lock(mutex_);
        copy = std::move(connections_);
        connections_.clear();
    }
    for (auto& [_, conn] : copy) {
        if (conn) conn->close();
    }
}

void ConnectionPool::evict() {
    std::lock_guard lock(mutex_);
    for (auto it = connections_.begin(); it != connections_.end();) {
        if (!it->second || !it->second->canSend()) {
            if (it->second) it->second->close();
            it = connections_.erase(it);
        } else {
            ++it;
        }
    }
}

std::uint32_t ConnectionPool::activeCount() const {
    std::lock_guard lock(mutex_);
    return static_cast<std::uint32_t>(connections_.size());
}

bool ConnectionPool::contains(const PeerId& peerId) const {
    std::lock_guard lock(mutex_);
    return connections_.find(peerId) != connections_.end();
}

}  // namespace p2p
