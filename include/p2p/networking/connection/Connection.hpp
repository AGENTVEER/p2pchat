#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/result/Result.hpp"
#include "p2p/security/Session.hpp"
#include "p2p/networking/transport/TransportInterfaces.hpp"
#include "p2p/networking/protocol/Frame.hpp"
#include "p2p/networking/protocol/BinaryFrameCodec.hpp"
#include "p2p/logging/Logger.hpp"
#include <memory>
#include <mutex>
#include <unordered_map>
#include <functional>

namespace p2p::networking {

class ConnectionStateMachine {
public:
    ConnectionStateMachine() : current_(common::ConnectionState::Disconnected) {}

    common::Result<void> transition(common::ConnectionEvent event) {
        switch (current_) {
            case common::ConnectionState::Disconnected:
                if (event == common::ConnectionEvent::ConnectRequested) {
                    current_ = common::ConnectionState::Connecting;
                    return common::Result<void>::ok();
                }
                break;
            case common::ConnectionState::Connecting:
                if (event == common::ConnectionEvent::IceEstablished) {
                    current_ = common::ConnectionState::Handshaking;
                    return common::Result<void>::ok();
                } else if (event == common::ConnectionEvent::ErrorOccurred) {
                    current_ = common::ConnectionState::Failed;
                    return common::Result<void>::ok();
                }
                break;
            case common::ConnectionState::Handshaking:
                if (event == common::ConnectionEvent::HandshakeComplete) {
                    current_ = common::ConnectionState::Connected;
                    return common::Result<void>::ok();
                } else if (event == common::ConnectionEvent::ErrorOccurred) {
                    current_ = common::ConnectionState::Failed;
                    return common::Result<void>::ok();
                }
                break;
            case common::ConnectionState::Connected:
                if (event == common::ConnectionEvent::CloseRequested) {
                    current_ = common::ConnectionState::Closing;
                    return common::Result<void>::ok();
                } else if (event == common::ConnectionEvent::ErrorOccurred || event == common::ConnectionEvent::SendFailed) {
                    current_ = common::ConnectionState::Failed;
                    return common::Result<void>::ok();
                }
                break;
            case common::ConnectionState::Closing:
                current_ = common::ConnectionState::Disconnected;
                return common::Result<void>::ok();
            case common::ConnectionState::Failed:
                if (event == common::ConnectionEvent::ConnectRequested) {
                    current_ = common::ConnectionState::Connecting;
                    return common::Result<void>::ok();
                }
                break;
        }
        return common::Error(common::ErrorCode::StateTransitionInvalid, "Invalid connection state transition");
    }

    [[nodiscard]] common::ConnectionState state() const noexcept { return current_; }
    [[nodiscard]] bool canSend() const noexcept { return current_ == common::ConnectionState::Connected; }
    [[nodiscard]] bool isTerminal() const noexcept { return current_ == common::ConnectionState::Disconnected || current_ == common::ConnectionState::Failed; }

private:
    common::ConnectionState current_;
};

class IConnectionListener {
public:
    virtual ~IConnectionListener() = default;
    virtual void onFrameReceived(const common::PeerId& peerId, const Frame& frame) = 0;
    virtual void onDisconnected(const common::PeerId& peerId) = 0;
    virtual void onError(const common::PeerId& peerId, const common::Error& error) = 0;
};

class IFrameSender {
public:
    virtual ~IFrameSender() = default;
    virtual common::Result<void> send(const common::PeerId& peerId, const Frame& frame) = 0;
};

class Connection : public std::enable_shared_from_this<Connection> {
public:
    Connection(common::PeerId peerId,
               std::unique_ptr<ITransport> transport,
               std::shared_ptr<security::SecureSession> session,
               std::shared_ptr<IFrameCodec> codec)
        : peerId_(peerId),
          transport_(std::move(transport)),
          session_(std::move(session)),
          codec_(std::move(codec)) {
        stateMachine_.transition(common::ConnectionEvent::ConnectRequested);
        stateMachine_.transition(common::ConnectionEvent::IceEstablished);
        stateMachine_.transition(common::ConnectionEvent::HandshakeComplete);
    }

    ~Connection() {
        close();
    }

    void setListener(std::shared_ptr<IConnectionListener> listener) {
        listener_ = std::move(listener);
    }

    void startReadLoop() {
        if (!transport_ || !transport_->isOpen()) return;

        auto self = shared_from_this();
        transport_->asyncReceive([this, self](common::Result<std::vector<uint8_t>> res) {
            if (!res.isOk()) {
                stateMachine_.transition(common::ConnectionEvent::ErrorOccurred);
                if (listener_) {
                    listener_->onDisconnected(peerId_);
                }
                return;
            }

            auto rawFrameRes = codec_->decode(res.value());
            if (!rawFrameRes.isOk()) {
                if (listener_) listener_->onError(peerId_, rawFrameRes.error());
                startReadLoop();
                return;
            }

            auto& rawFrame = rawFrameRes.value();
            
            // Decrypt frame payload
            security::EncryptedPayload enc;
            enc.ciphertext = rawFrame.payload;
            enc.nonce = rawFrame.nonce;
            enc.authTag = rawFrame.authTag;

            auto decryptedRes = session_->decrypt(enc);
            if (!decryptedRes.isOk()) {
                if (listener_) listener_->onError(peerId_, decryptedRes.error());
                startReadLoop();
                return;
            }

            Frame plainFrame = rawFrame;
            plainFrame.payload = std::move(decryptedRes.value());

            if (listener_) {
                listener_->onFrameReceived(peerId_, plainFrame);
            }

            startReadLoop();
        });
    }

    common::Result<void> send(const Frame& frame) {
        if (!stateMachine_.canSend()) {
            return common::Error(common::ErrorCode::ConnectionClosed, "Connection is not in Connected state");
        }

        // Encrypt payload
        auto encRes = session_->encrypt(frame.payload);
        if (!encRes.isOk()) {
            return encRes.error();
        }

        auto& enc = encRes.value();
        Frame wireFrame = frame;
        wireFrame.payload = std::move(enc.ciphertext);
        wireFrame.nonce = enc.nonce;
        wireFrame.authTag = enc.authTag;
        wireFrame.header.payloadLength = static_cast<uint32_t>(wireFrame.payload.size());

        auto encodedRes = codec_->encode(wireFrame);
        if (!encodedRes.isOk()) return encodedRes.error();

        auto sendRes = transport_->send(encodedRes.value());
        if (!sendRes.isOk()) {
            stateMachine_.transition(common::ConnectionEvent::SendFailed);
            return sendRes.error();
        }

        return common::Result<void>::ok();
    }

    common::Result<void> performRekey() {
        auto nextParamsRes = session_->generateNextKeyParams();
        if (!nextParamsRes.isOk()) return nextParamsRes.error();

        Frame rekeyFrame;
        rekeyFrame.header.type = common::MessageType::Rekey;
        rekeyFrame.payload = nextParamsRes.value();

        auto sendRes = send(rekeyFrame);
        if (!sendRes.isOk()) return sendRes.error();

        session_->applyRekey(nextParamsRes.value());
        return common::Result<void>::ok();
    }

    void close() {
        stateMachine_.transition(common::ConnectionEvent::CloseRequested);
        if (transport_) {
            transport_->close();
        }
    }

    [[nodiscard]] common::ConnectionState state() const noexcept { return stateMachine_.state(); }
    [[nodiscard]] const common::PeerId& peerId() const noexcept { return peerId_; }

private:
    common::PeerId peerId_;
    std::unique_ptr<ITransport> transport_;
    std::shared_ptr<security::SecureSession> session_;
    std::shared_ptr<IFrameCodec> codec_;
    std::shared_ptr<IConnectionListener> listener_;
    ConnectionStateMachine stateMachine_{};
};

class ConnectionPool {
public:
    explicit ConnectionPool(uint32_t maxConnections = 100) : maxConnections_(maxConnections) {}

    common::Result<void> add(const common::PeerId& peerId, std::shared_ptr<Connection> conn) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (connections_.size() >= maxConnections_) {
            return common::Error(common::ErrorCode::StorageQuotaExceeded, "Max connection pool limit reached");
        }
        connections_[peerId] = std::move(conn);
        return common::Result<void>::ok();
    }

    common::Result<std::shared_ptr<Connection>> get(const common::PeerId& peerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = connections_.find(peerId);
        if (it == connections_.end()) {
            return common::Error(common::ErrorCode::NotFound, "No active connection for peer");
        }
        return it->second;
    }

    void remove(const common::PeerId& peerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        connections_.erase(peerId);
    }

    [[nodiscard]] bool contains(const common::PeerId& peerId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        return connections_.find(peerId) != connections_.end();
    }

    [[nodiscard]] uint32_t activeCount() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<uint32_t>(connections_.size());
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& [_, conn] : connections_) {
            conn->close();
        }
        connections_.clear();
    }

private:
    mutable std::mutex mutex_;
    uint32_t maxConnections_;
    std::unordered_map<common::PeerId, std::shared_ptr<Connection>> connections_;
};

} // namespace p2p::networking
