// src/p2p/domain/file_transfer/FileTransferStateMachine.cpp

#include "p2p/domain/file_transfer/FileTransferStateMachine.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

namespace {

struct TransitionEntry {
    TransferStatus from;
    TransferEvent  event;
    TransferStatus to;
};

constexpr TransitionEntry TRANSITIONS[] = {
    // PENDING
    {TransferStatus::PENDING,   TransferEvent::START,           TransferStatus::ACTIVE},
    {TransferStatus::PENDING,   TransferEvent::CANCEL,          TransferStatus::ABORTED},
    {TransferStatus::PENDING,   TransferEvent::ERROR,           TransferStatus::FAILED},

    // ACTIVE
    {TransferStatus::ACTIVE,    TransferEvent::PAUSE,           TransferStatus::PAUSED},
    {TransferStatus::ACTIVE,    TransferEvent::CHUNK_COMPLETE,  TransferStatus::ACTIVE},
    {TransferStatus::ACTIVE,    TransferEvent::ALL_CHUNKS_DONE, TransferStatus::VERIFYING},
    {TransferStatus::ACTIVE,    TransferEvent::CANCEL,          TransferStatus::ABORTED},
    {TransferStatus::ACTIVE,    TransferEvent::ERROR,           TransferStatus::FAILED},

    // PAUSED
    {TransferStatus::PAUSED,    TransferEvent::RESUME,          TransferStatus::ACTIVE},
    {TransferStatus::PAUSED,    TransferEvent::CANCEL,          TransferStatus::ABORTED},
    {TransferStatus::PAUSED,    TransferEvent::ERROR,           TransferStatus::FAILED},

    // VERIFYING
    {TransferStatus::VERIFYING, TransferEvent::VERIFIED,        TransferStatus::COMPLETE},
    {TransferStatus::VERIFYING, TransferEvent::VERIFY_FAILED,   TransferStatus::FAILED},
    {TransferStatus::VERIFYING, TransferEvent::CANCEL,          TransferStatus::ABORTED},
    {TransferStatus::VERIFYING, TransferEvent::ERROR,           TransferStatus::FAILED},
};

}  // namespace

std::optional<TransferStatus> FileTransferStateMachine::nextState(
    TransferStatus current, TransferEvent event) noexcept {
    for (const auto& t : TRANSITIONS) {
        if (t.from == current && t.event == event) {
            return t.to;
        }
    }
    return std::nullopt;
}

Result<void> FileTransferStateMachine::transition(TransferEvent event) noexcept {
    auto next = nextState(current_, event);
    if (!next.has_value()) {
        return std::unexpected(Error::make(
            ErrorCode::InvalidState,
            std::string{"Invalid file transfer transition: "} +
            std::string{toString(current_)}
        ));
    }
    current_ = *next;
    return {};
}

bool FileTransferStateMachine::isTerminal() const noexcept {
    return current_ == TransferStatus::COMPLETE ||
           current_ == TransferStatus::FAILED   ||
           current_ == TransferStatus::ABORTED;
}

bool FileTransferStateMachine::canTransfer() const noexcept {
    return current_ == TransferStatus::ACTIVE;
}

}  // namespace p2p
