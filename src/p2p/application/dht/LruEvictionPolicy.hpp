#pragma once

// src/p2p/application/dht/LruEvictionPolicy.hpp

#include "p2p/domain/dht/IKBucketEvictionPolicy.hpp"

namespace p2p {

class LruEvictionPolicy : public IKBucketEvictionPolicy {
public:
    [[nodiscard]] Contact selectEvictCandidate(std::span<const Contact> contacts) const override;
};

class LeastReliableEvictionPolicy : public IKBucketEvictionPolicy {
public:
    [[nodiscard]] Contact selectEvictCandidate(std::span<const Contact> contacts) const override;
};

}  // namespace p2p
