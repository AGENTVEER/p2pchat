// src/p2p/infrastructure/networking/connection/Connection.cpp

#include "p2p/infrastructure/networking/connection/Connection.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/serialization/BinaryFrameCodec.hpp"

namespace p2p {

Connection::Connection(
    PeerId                         peerId,
    std::unique_ptr<ITransport>    transport,
    std::unique_ptr<SecureSession> session,
    std::shared_ptr<IFrameCodec>   codec) noexcept
    : peerId_{std::move(peerId)},
      transport_{std::move(transport)},
      session_{std::move(session)},
      codec_{codec ? std::move(codec) : std::make_shared<BinaryFrameCodec>()} {
    // Transition to CONNECTED state upon initial construction with valid session
    (void)stateMachine_.transition(ConnectionEvent::CONNECT_REQUESTED);
    (void)stateMachine_.transition(ConnectionEvent::HANDSHAKE_COMPLETE);
}

Connection::~Connection() {
    close();
}

Connection::Connection(Connection&& other) noexcept {
    std::lock_guard lock(other.mutex_);
    peerId_ = std::move(other.peerId_);
    transport_ = std::move(other.transport_);
    session_ = std::move(other.session_);
    codec_ = std::move(other.codec_);
    listener_ = std::move(other.listener_);
    stateMachine_ = other.stateMachine_;
    running_ = other.running_.load();
    if (other.readThread_.joinable()) {
        readThread_ = std::move(other.readThread_);
    }
}

Connection& Connection::operator=(Connection&& other) noexcept {
    if (this != &other) {
        close();
        std::scoped_lock lock(mutex_, other.mutex_);
        peerId_ = std::move(other.peerId_);
        transport_ = std::move(other.transport_);
        session_ = std::move(other.session_);
        codec_ = std::move(other.codec_);
        listener_ = std::move(other.listener_);
        stateMachine_ = other.stateMachine_;
        running_ = other.running_.load();
        if (other.readThread_.joinable()) {
            readThread_ = std::move(other.readThread_);
        }
    }
    return *this;
}

ConnectionState Connection::state() const noexcept {
    std::lock_guard lock(mutex_);
    return stateMachine_.state();
}

bool Connection::canSend() const noexcept {
    std::lock_guard lock(mutex_);
    return stateMachine_.canSend();
}

Result<void> Connection::send(const Frame& frame) {
    std::lock_guard lock(mutex_);
    if (!stateMachine_.canSend()) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Cannot send in state: " + std::string{toString(stateMachine_.state())}));
    }

    if (!session_ || !transport_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "Missing session or transport"));
    }

    // Rekeying check if sequence volume limit is approached
    if (session_->needsRekey()) {
        (void)performRekey();
    }

    // Encrypt frame payload with session AEAD
    auto encRes = session_->encrypt(frame.payload);
    if (!encRes.has_value()) {
        return std::unexpected(encRes.error());
    }

    // Wrap in encoded binary frame
    Frame wireFrame = frame;
    wireFrame.payload = encRes->ciphertext;
    wireFrame.nonce = encRes->nonce;
    wireFrame.authTag = encRes->authTag;

    auto encodedRes = codec_->encode(wireFrame);
    if (!encodedRes.has_value()) {
        return std::unexpected(encodedRes.error());
    }

    auto sendRes = transport_->send(*encodedRes);
    if (!sendRes.has_value()) {
        (void)stateMachine_.transition(ConnectionEvent::SEND_FAILED);
        return std::unexpected(sendRes.error());
    }

    return {};
}

void Connection::setListener(std::shared_ptr<IConnectionListener> listener) {
    std::lock_guard lock(mutex_);
    listener_ = std::move(listener);
}

void Connection::close() {
    running_ = false;
    {
        std::lock_guard lock(mutex_);
        (void)stateMachine_.transition(ConnectionEvent::CLOSE_REQUESTED);
        if (transport_) {
            transport_->close();
        }
    }
    if (readThread_.joinable() && std::this_thread::get_id() != readThread_.get_id()) {
        readThread_.join();
    }
}

void Connection::startReadLoop() {
    if (running_.exchange(true)) return;
    readThread_ = std::thread([this] { readLoopWorker(); });
}

void Connection::readLoopWorker() {
    while (running_) {
        std::vector<std::byte> rawData;
        {
            std::lock_guard lock(mutex_);
            if (!transport_ || !transport_->isOpen()) break;
        }

        auto recvRes = transport_->receive(65536);
        if (!recvRes.has_value()) {
            std::shared_ptr<IConnectionListener> l;
            {
                std::lock_guard lock(mutex_);
                (void)stateMachine_.transition(ConnectionEvent::ERROR);
                l = listener_;
            }
            if (l) l->onDisconnected(peerId_);
            break;
        }

        // Decode frame
        auto frameRes = codec_->decode(*recvRes);
        if (!frameRes.has_value()) {
            continue; // dropped corrupted frame
        }

        // Decrypt payload
        EncryptedPayload payload;
        payload.ciphertext = frameRes->payload;
        payload.nonce = frameRes->nonce;
        payload.authTag = frameRes->authTag;

        auto decRes = session_->decrypt(payload);
        if (!decRes.has_value()) {
            continue; // dropped failed authentication / replay
        }

        Frame plaintextFrame = *frameRes;
        plaintextFrame.payload = std::move(*decRes);

        std::shared_ptr<IConnectionListener> l;
        {
            std::lock_guard lock(mutex_);
            l = listener_;
        }
        if (l) {
            l->onFrameReceived(peerId_, plaintextFrame);
        }
    }
    running_ = false;
}

void Connection::onHeartbeatTimeout() {
    std::lock_guard lock(mutex_);
    (void)stateMachine_.transition(ConnectionEvent::ERROR);
    if (transport_) transport_->close();
}

Result<void> Connection::performRekey() {
    auto keyParams = session_->generateNextKeyParams();
    if (!keyParams.has_value()) return std::unexpected(keyParams.error());

    Frame rekeyFrame;
    rekeyFrame.header.type = MessageType::REKEY;
    rekeyFrame.payload = *keyParams;

    // Encrypt with OLD key and send
    auto encRes = session_->encrypt(rekeyFrame.payload);
    if (encRes.has_value()) {
        Frame wireFrame = rekeyFrame;
        wireFrame.payload = encRes->ciphertext;
        wireFrame.nonce = encRes->nonce;
        wireFrame.authTag = encRes->authTag;

        auto encoded = codec_->encode(wireFrame);
        if (encoded.has_value() && transport_) {
            (void)transport_->send(*encoded);
        }
    }

    // Apply new key AFTER sending
    return session_->applyRekey(*keyParams);
}

}  // namespace p2p
