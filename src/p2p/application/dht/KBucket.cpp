// src/p2p/application/dht/KBucket.cpp

#include "p2p/application/dht/KBucket.hpp"

#include <algorithm>

namespace p2p {

bool KBucket::addContact(const Contact& contact) {
    std::lock_guard lock(mutex_);
    for (auto& c : contacts_) {
        if (c.nodeId == contact.nodeId) {
            c = contact;
            c.lastSeen = Timestamp::now();
            return true;
        }
    }

    if (contacts_.size() < K) {
        contacts_.push_back(contact);
        return true;
    }

    if (evictionPolicy_) {
        Contact toEvict = evictionPolicy_->selectEvictCandidate(contacts_);
        auto it = std::find_if(contacts_.begin(), contacts_.end(), [&](const Contact& c) {
            return c.nodeId == toEvict.nodeId;
        });
        if (it != contacts_.end()) {
            *it = contact;
            return true;
        }
    }

    return false; // bucket full
}

void KBucket::removeContact(const PeerId& nodeId) {
    std::lock_guard lock(mutex_);
    contacts_.erase(
        std::remove_if(contacts_.begin(), contacts_.end(), [&](const Contact& c) {
            return c.nodeId == nodeId;
        }),
        contacts_.end()
    );
}

void KBucket::updateLastSeen(const PeerId& nodeId) {
    std::lock_guard lock(mutex_);
    for (auto& c : contacts_) {
        if (c.nodeId == nodeId) {
            c.lastSeen = Timestamp::now();
            break;
        }
    }
}

std::vector<Contact> KBucket::contacts() const {
    std::lock_guard lock(mutex_);
    return contacts_;
}

bool KBucket::isFull() const {
    std::lock_guard lock(mutex_);
    return contacts_.size() >= K;
}

std::size_t KBucket::size() const {
    std::lock_guard lock(mutex_);
    return contacts_.size();
}

}  // namespace p2p
