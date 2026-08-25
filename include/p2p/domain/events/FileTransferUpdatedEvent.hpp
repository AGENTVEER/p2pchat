#pragma once

// include/p2p/domain/events/FileTransferUpdatedEvent.hpp

#include "p2p/common/valueobjects/Timestamp.hpp"
#include "p2p/common/valueobjects/TransferId.hpp"
#include "p2p/domain/events/DomainEvent.hpp"
#include "p2p/domain/file_transfer/TransferStatus.hpp"

#include <cstdint>

namespace p2p {

class FileTransferUpdatedEvent : public DomainEvent {
public:
    TransferId     transferId;
    TransferStatus status{TransferStatus::PENDING};
    std::uint32_t  chunksDone{0};
    Timestamp      eventTimestamp{Timestamp::now()};

    FileTransferUpdatedEvent() noexcept = default;
    FileTransferUpdatedEvent(TransferId tId, TransferStatus s, std::uint32_t cd, Timestamp ts = Timestamp::now()) noexcept
        : transferId{std::move(tId)}, status{s}, chunksDone{cd}, eventTimestamp{ts} {}

    [[nodiscard]] Timestamp        timestamp() const noexcept override { return eventTimestamp; }
    [[nodiscard]] std::string_view eventType() const noexcept override { return "FileTransferUpdatedEvent"; }
};

}  // namespace p2p
