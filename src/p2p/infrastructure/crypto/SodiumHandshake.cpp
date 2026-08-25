// src/p2p/infrastructure/crypto/SodiumHandshake.cpp

#include "p2p/infrastructure/crypto/SodiumHandshake.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/domain/security/SecureSession.hpp"
#include "p2p/infrastructure/crypto/SodiumKeyExchange.hpp"
#include "p2p/infrastructure/crypto/SodiumSigner.hpp"
#include "p2p/ports/networking/ITransport.hpp"

#include "handshake.pb.h"
#include <sodium.h>

namespace p2p {

namespace {

std::vector<std::byte> makeSignaturePayload(const PublicKey& ephemeralPub, std::int64_t ts) {
    std::vector<std::byte> data(32 + 8);
    std::copy_n(ephemeralPub.value.begin(), 32, data.begin());
    for (std::size_t i = 0; i < 8; ++i) {
        data[32 + i] = static_cast<std::byte>((ts >> (56 - i * 8)) & 0xFF);
    }
    return data;
}

}  // namespace

SodiumHandshake::SodiumHandshake(
    std::shared_ptr<ISigner>         signer,
    std::shared_ptr<IKeyDerivation>  kdf,
    std::shared_ptr<ICryptoProvider> crypto) noexcept
    : signer_{std::move(signer)}, kdf_{std::move(kdf)}, crypto_{std::move(crypto)} {}

Result<std::unique_ptr<SecureSession>> SodiumHandshake::perform(
    ITransport&   transport,
    const PeerId& peerId,
    HandshakeRole role) {
    SodiumKeyExchange ephemeralKex;
    const auto myEphemeralPub = ephemeralKex.getPublicKey();
    const auto now = Timestamp::now().epochMs;

    const auto sigPayload = makeSignaturePayload(myEphemeralPub, now);
    const auto mySignature = signer_->sign(sigPayload);

    if (role == HandshakeRole::INITIATOR) {
        // 1. Send HandshakeInit
        proto::HandshakeInitProto initProto;
        initProto.set_version(1);
        initProto.mutable_ephemeral_public_key()->set_value(myEphemeralPub.value.data(), 32);
        initProto.set_signature(mySignature.data(), mySignature.size());
        initProto.mutable_timestamp()->set_epoch_ms(now);

        std::string initSerialized;
        initProto.SerializeToString(&initSerialized);
        auto sendRes = transport.send(std::span<const std::byte>(
            reinterpret_cast<const std::byte*>(initSerialized.data()), initSerialized.size()
        ));
        if (!sendRes.has_value()) return std::unexpected(sendRes.error());

        // 2. Receive HandshakeResponse
        auto recvRes = transport.receive(4096);
        if (!recvRes.has_value()) return std::unexpected(recvRes.error());

        proto::HandshakeResponseProto respProto;
        if (!respProto.ParseFromArray(recvRes->data(), static_cast<int>(recvRes->size()))) {
            return std::unexpected(Error::make(ErrorCode::HandshakeFailed, "Failed to parse HandshakeResponse"));
        }

        PublicKey peerEphemeralPub;
        std::copy_n(reinterpret_cast<const std::byte*>(respProto.ephemeral_public_key().value().data()), 32, peerEphemeralPub.value.begin());

        // Verify responder signature
        const auto respSigPayload = makeSignaturePayload(peerEphemeralPub, respProto.timestamp().epoch_ms());
        std::span<const std::byte> respSig(reinterpret_cast<const std::byte*>(respProto.signature().data()), respProto.signature().size());

        // 3. Compute shared secret
        auto sharedRes = ephemeralKex.computeShared(peerEphemeralPub);
        if (!sharedRes.has_value()) return std::unexpected(sharedRes.error());

        // Derive send/receive keys (initiator sendKey = p2p_session_a2b, recvKey = p2p_session_b2a)
        auto sendKeyRes = kdf_->derive(*sharedRes, "p2p_session_a2b");
        if (!sendKeyRes.has_value()) return std::unexpected(sendKeyRes.error());
        auto recvKeyRes = kdf_->derive(*sharedRes, "p2p_session_b2a");
        if (!recvKeyRes.has_value()) return std::unexpected(recvKeyRes.error());

        SessionId sessId = SessionId::generate();
        if (respProto.session_id().size() == 16) {
            std::copy_n(reinterpret_cast<const std::byte*>(respProto.session_id().data()), 16, sessId.value.begin());
        }

        return std::make_unique<SecureSession>(
            sessId,
            peerId,
            SendCryptoState{std::move(*sendKeyRes)},
            ReceiveCryptoState{std::move(*recvKeyRes)},
            crypto_,
            kdf_
        );
    } else {
        // RESPONDER role:
        // 1. Receive HandshakeInit
        auto recvRes = transport.receive(4096);
        if (!recvRes.has_value()) return std::unexpected(recvRes.error());

        proto::HandshakeInitProto initProto;
        if (!initProto.ParseFromArray(recvRes->data(), static_cast<int>(recvRes->size()))) {
            return std::unexpected(Error::make(ErrorCode::HandshakeFailed, "Failed to parse HandshakeInit"));
        }

        PublicKey peerEphemeralPub;
        std::copy_n(reinterpret_cast<const std::byte*>(initProto.ephemeral_public_key().value().data()), 32, peerEphemeralPub.value.begin());

        // 2. Send HandshakeResponse
        SessionId sessId = SessionId::generate();

        proto::HandshakeResponseProto respProto;
        respProto.set_version(1);
        respProto.mutable_ephemeral_public_key()->set_value(myEphemeralPub.value.data(), 32);
        respProto.set_signature(mySignature.data(), mySignature.size());
        respProto.mutable_timestamp()->set_epoch_ms(now);
        respProto.set_session_id(sessId.value.data(), 16);

        std::string respSerialized;
        respProto.SerializeToString(&respSerialized);
        auto sendRes = transport.send(std::span<const std::byte>(
            reinterpret_cast<const std::byte*>(respSerialized.data()), respSerialized.size()
        ));
        if (!sendRes.has_value()) return std::unexpected(sendRes.error());

        // 3. Compute shared secret
        auto sharedRes = ephemeralKex.computeShared(peerEphemeralPub);
        if (!sharedRes.has_value()) return std::unexpected(sharedRes.error());

        // Responder sendKey = p2p_session_b2a, recvKey = p2p_session_a2b
        auto sendKeyRes = kdf_->derive(*sharedRes, "p2p_session_b2a");
        if (!sendKeyRes.has_value()) return std::unexpected(sendKeyRes.error());
        auto recvKeyRes = kdf_->derive(*sharedRes, "p2p_session_a2b");
        if (!recvKeyRes.has_value()) return std::unexpected(recvKeyRes.error());

        return std::make_unique<SecureSession>(
            sessId,
            peerId,
            SendCryptoState{std::move(*sendKeyRes)},
            ReceiveCryptoState{std::move(*recvKeyRes)},
            crypto_,
            kdf_
        );
    }
}

}  // namespace p2p
