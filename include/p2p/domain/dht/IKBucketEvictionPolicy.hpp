#pragma once

// include/p2p/domain/dht/IKBucketEvictionPolicy.hpp

#include "p2p/domain/dht/Contact.hpp"

#include <span>

namespace p2p {

/// Strategy interface for deciding which contact to evict when a K-Bucket is full.
class IKBucketEvictionPolicy {
public:
    virtual ~IKBucketEvictionPolicy() noexcept = default;

    [[nodiscard]] virtual Contact selectEvictCandidate(std::span<const Contact> contacts) const = 0;
};

}  // namespace p2p
