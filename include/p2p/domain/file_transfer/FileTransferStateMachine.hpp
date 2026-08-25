#pragma once

// include/p2p/domain/file_transfer/FileTransferStateMachine.hpp

#include "p2p/common/Result.hpp"
#include "p2p/domain/file_transfer/TransferStatus.hpp"

#include <optional>
#include <vector>

namespace p2p {

/// Deterministic state machine for a single file transfer lifecycle.
///
/// PENDING  --START-->           ACTIVE
/// ACTIVE   --PAUSE-->           PAUSED
/// PAUSED   --RESUME-->          ACTIVE
/// ACTIVE   --ALL_CHUNKS_DONE--> VERIFYING
/// VERIFYING--VERIFIED-->        COMPLETE
/// VERIFYING--VERIFY_FAILED-->   FAILED
/// ANY (except COMPLETE) --CANCEL--> ABORTED
/// ANY (except COMPLETE) --ERROR-->  FAILED
class FileTransferStateMachine {
public:
    FileTransferStateMachine() noexcept = default;
    explicit FileTransferStateMachine(TransferStatus initial) noexcept : current_{initial} {}

    [[nodiscard]] Result<void>   transition(TransferEvent event) noexcept;
    [[nodiscard]] TransferStatus state() const noexcept { return current_; }
    [[nodiscard]] bool           isTerminal() const noexcept;
    [[nodiscard]] bool           canTransfer() const noexcept;

private:
    TransferStatus current_{TransferStatus::PENDING};

    [[nodiscard]] static std::optional<TransferStatus> nextState(
        TransferStatus current, TransferEvent event) noexcept;
};

}  // namespace p2p
