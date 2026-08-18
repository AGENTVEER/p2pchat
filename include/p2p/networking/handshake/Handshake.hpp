#pragma once

#include "p2p/security/CryptoInterfaces.hpp"
#include "p2p/security/Session.hpp"
#include "p2p/networking/transport/TransportInterfaces.hpp"
#include "p2p/common/result/Result.hpp"
#include <memory>
#include <future>

namespace p2p::networking {

class IHandshake {
public:
    virtual ~IHandshake() = default;
    virtual common::Result<std::shared_ptr<security::SecureSession>> perform(
        ITransport& transport, const common::PeerId& peerId, common::HandshakeRole role) = 0;
};

class Handshake : public IHandshake {
public:
    Handshake(std::shared_ptr<security::ISigner> signer,
              std::shared_ptr<security::IKeyExchange> keyExchange,
              std::shared_ptr<security::IKeyDerivation> keyDerivation,
              std::shared_ptr<security::ICryptoProvider> cryptoProvider)
        : signer_(std::move(signer)),
          keyExchange_(std::move(keyExchange)),
          keyDerivation_(std::move(keyDerivation)),
          cryptoProvider_(std::move(cryptoProvider)) {}

    common::Result<std::shared_ptr<security::SecureSession>> perform(
        ITransport& transport, const common::PeerId& peerId, common::HandshakeRole role) override {
        
        // 1. Generate ephemeral public key & sign it
        auto localPub = keyExchange_->getPublicKey();
        auto sig = signer_->sign(localPub.data);

        // Frame structure: [32B localPub][64B signature]
        std::vector<uint8_t> handshakeFrame(32 + 64);
        std::memcpy(handshakeFrame.data(), localPub.rawData(), 32);
        std::memcpy(handshakeFrame.data() + 32, sig.data(), 64);

        if (role == common::HandshakeRole::Initiator) {
            auto sendRes = transport.send(handshakeFrame);
            if (!sendRes.isOk()) return sendRes.error();
        }

        // Wait synchronously for peer handshake payload
        std::promise<common::Result<std::vector<uint8_t>>> promise;
        auto future = promise.get_future();
        transport.asyncReceive([&promise](common::Result<std::vector<uint8_t>> res) {
            promise.set_value(std::move(res));
        });

        if (future.wait_for(std::chrono::seconds(5)) != std::future_status::ready) {
            return common::Error(common::ErrorCode::Timeout, "Handshake timed out");
        }

        auto peerFrameRes = future.get();
        if (!peerFrameRes.isOk()) return peerFrameRes.error();
        auto& peerFrame = peerFrameRes.value();

        if (peerFrame.size() < 32 + 64) {
            return common::Error(common::ErrorCode::HandshakeFailed, "Invalid peer handshake frame length");
        }

        common::PublicKey peerPub;
        std::memcpy(peerPub.rawData(), peerFrame.data(), 32);
        std::array<uint8_t, 64> peerSig;
        std::memcpy(peerSig.data(), peerFrame.data() + 32, 64);

        // Verify remote peer signature if known
        if (peerId != common::PeerId{}) {
            // Ed25519 verification with expected peer pubkey
            if (!signer_->verify(peerPub.data, peerSig, peerPub)) {
                return common::Error(common::ErrorCode::SignatureInvalid, "Peer handshake signature invalid");
            }
        }

        if (role == common::HandshakeRole::Responder) {
            auto sendRes = transport.send(handshakeFrame);
            if (!sendRes.isOk()) return sendRes.error();
        }

        // 2. Compute shared secret
        auto sharedSecret = keyExchange_->computeShared(peerPub);

        // 3. Derive keys
        auto sendKey = keyDerivation_->derive(sharedSecret, 
            role == common::HandshakeRole::Initiator ? "p2p_chat_init_send" : "p2p_chat_resp_send");
        auto recvKey = keyDerivation_->derive(sharedSecret, 
            role == common::HandshakeRole::Initiator ? "p2p_chat_resp_send" : "p2p_chat_init_send");

        common::SessionId sid; // derive session ID
        std::memcpy(sid.rawData(), sharedSecret.data(), 16);

        return std::make_shared<security::SecureSession>(
            sid, peerId, sendKey, recvKey, cryptoProvider_, keyDerivation_);
    }

private:
    std::shared_ptr<security::ISigner> signer_;
    std::shared_ptr<security::IKeyExchange> keyExchange_;
    std::shared_ptr<security::IKeyDerivation> keyDerivation_;
    std::shared_ptr<security::ICryptoProvider> cryptoProvider_;
};

} // namespace p2p::networking
