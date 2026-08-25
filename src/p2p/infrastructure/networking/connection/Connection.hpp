#pragma once

// src/p2p/infrastructure/networking/connection/Connection.hpp

#include "p2p/common/Result.hpp"
#include "p2p/common/valueobjects/PeerId.hpp"
#include "p2p/domain/connection/ConnectionStateMachine.hpp"
#include "p2p/domain/connection/IConnectionListener.hpp"
#include "p2p/domain/protocol/Frame.hpp"
#include "p2p/domain/protocol/IFrameCodec.hpp"
#include "p2p/domain/security/SecureSession.hpp"
#include "p2p/ports/networking/ITransport.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

namespace p2p {

class Connection {
public:
    Connection(
        PeerId                         peerId,
        std::unique_ptr<ITransport>    transport,
        std::unique_ptr<SecureSession> session,
        std::shared_ptr<IFrameCodec>   codec = nullptr) noexcept;
    ~Connection();

    // Move-only
    Connection(Connection&&) noexcept;
    Connection& operator=(Connection&&) noexcept;
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    [[nodiscard]] const PeerId&   peerId() const noexcept { return peerId_; }
    [[nodiscard]] ConnectionState state() const noexcept;
    [[nodiscard]] bool            canSend() const noexcept;

    [[nodiscard]] Result<void> send(const Frame& frame);
    void                      setListener(std::shared_ptr<IConnectionListener> listener);
    void                      close();

    void startReadLoop();

private:
    PeerId                             peerId_;
    std::unique_ptr<ITransport>        transport_;
    std::unique_ptr<SecureSession>     session_;
    std::shared_ptr<IFrameCodec>       codec_;
    std::shared_ptr<IConnectionListener> listener_;
    mutable std::mutex                 mutex_;
    ConnectionStateMachine             stateMachine_;
    std::atomic<bool>                  running_{false};
    std::thread                        readThread_;

    void onHeartbeatTimeout();
    [[nodiscard]] Result<void> performRekey();
    void readLoopWorker();
};

}  // namespace p2p
