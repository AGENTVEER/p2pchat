#pragma once

// include/p2p/ports/persistence/IPeerRepository.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/peer/PeerRecord.hpp"

#include <cstdint>
#include <vector>

namespace p2p {

class IPeerRepository {
public:
    virtual ~IPeerRepository() noexcept = default;

    [[nodiscard]] virtual Result<void>              save(const PeerRecord& rec) = 0;
    [[nodiscard]] virtual Result<PeerRecord>        getById(const PeerId& id) = 0;
    [[nodiscard]] virtual Result<std::vector<PeerRecord>> listAll() = 0;
    [[nodiscard]] virtual Result<void>              deleteById(const PeerId& id) = 0;
    [[nodiscard]] virtual Result<void>              incrementFailCount(const PeerId& id) = 0;
    [[nodiscard]] virtual Result<void>              resetFailCount(const PeerId& id) = 0;
    [[nodiscard]] virtual Result<int>               deleteStale(std::int64_t olderThanMs) = 0;
};

}  // namespace p2p
