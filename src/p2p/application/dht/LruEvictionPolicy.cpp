// src/p2p/application/dht/LruEvictionPolicy.cpp

#include "p2p/application/dht/LruEvictionPolicy.hpp"

#include <algorithm>

namespace p2p {

Contact LruEvictionPolicy::selectEvictCandidate(std::span<const Contact> contacts) const {
    if (contacts.empty()) return Contact{};
    auto oldest = std::min_element(contacts.begin(), contacts.end(), [](const Contact& a, const Contact& b) {
        return a.lastSeen.epochMs < b.lastSeen.epochMs;
    });
    return *oldest;
}

Contact LeastReliableEvictionPolicy::selectEvictCandidate(std::span<const Contact> contacts) const {
    if (contacts.empty()) return Contact{};
    auto worst = std::max_element(contacts.begin(), contacts.end(), [](const Contact& a, const Contact& b) {
        return a.failCount < b.failCount;
    });
    return *worst;
}

}  // namespace p2p
