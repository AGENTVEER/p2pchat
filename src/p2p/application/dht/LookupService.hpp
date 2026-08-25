#pragma once

// src/p2p/application/dht/LookupService.hpp

#include "p2p/application/dht/RoutingTable.hpp"
#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/dht/Contact.hpp"

#include <memory>
#include <vector>

namespace p2p {

class LookupService {
public:
    static constexpr std::size_t ALPHA = 3; // alpha concurrency

    explicit LookupService(std::shared_ptr<RoutingTable> routingTable) noexcept
        : routingTable_{std::move(routingTable)} {}

    [[nodiscard]] Result<std::vector<Contact>> lookup(const PeerId& target);

private:
    std::shared_ptr<RoutingTable> routingTable_;
};

}  // namespace p2p
