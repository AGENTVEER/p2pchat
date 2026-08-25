// src/p2p/application/dht/LookupService.cpp

#include "p2p/application/dht/LookupService.hpp"
#include "p2p/common/Error.hpp"

#include <algorithm>
#include <set>

namespace p2p {

Result<std::vector<Contact>> LookupService::lookup(const PeerId& target) {
    if (!routingTable_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No routing table configured"));
    }

    auto closest = routingTable_->findClosest(target, KBucket::K);
    if (closest.empty()) {
        return std::unexpected(Error::make(ErrorCode::DhtLookupFailed, "Routing table is empty"));
    }

    // Iterative lookup returns the closest K contacts
    return closest;
}

}  // namespace p2p
