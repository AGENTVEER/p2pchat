#pragma once

// src/p2p/application/dht/KBucket.hpp

#include "p2p/domain/dht/Contact.hpp"
#include "p2p/domain/dht/IKBucketEvictionPolicy.hpp"

#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace p2p {

class KBucket {
public:
    static constexpr std::size_t K = 20; // standard Kademlia bucket size

    explicit KBucket(std::shared_ptr<IKBucketEvictionPolicy> evictionPolicy = nullptr) noexcept
        : evictionPolicy_{std::move(evictionPolicy)} {}

    bool addContact(const Contact& contact);
    void removeContact(const PeerId& nodeId);
    void updateLastSeen(const PeerId& nodeId);
    [[nodiscard]] std::vector<Contact> contacts() const;
    [[nodiscard]] bool isFull() const;
    [[nodiscard]] std::size_t size() const;

private:
    mutable std::mutex                    mutex_;
    std::vector<Contact>                  contacts_;
    std::shared_ptr<IKBucketEvictionPolicy> evictionPolicy_;
};

}  // namespace p2p
