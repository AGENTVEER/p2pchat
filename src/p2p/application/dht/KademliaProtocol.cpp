// src/p2p/application/dht/KademliaProtocol.cpp

#include "p2p/application/dht/KademliaProtocol.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/crypto/SodiumSigner.hpp"

#include "dht.pb.h"

namespace p2p {

KademliaProtocol::KademliaProtocol(
    PeerId                         selfId,
    PublicKey                      selfPubKey,
    std::shared_ptr<ISigner>       signer,
    std::shared_ptr<RoutingTable>  routingTable,
    std::shared_ptr<DHTStorage>    storage,
    std::shared_ptr<IDatagramSocket> socket) noexcept
    : selfId_{std::move(selfId)},
      selfPubKey_{std::move(selfPubKey)},
      signer_{std::move(signer)},
      routingTable_{std::move(routingTable)},
      storage_{std::move(storage)},
      socket_{std::move(socket)} {}

void KademliaProtocol::onDatagramReceived(const PeerEndpoint& endpoint, std::span<const std::byte> data) {
    proto::DHTDatagramProto proto;
    if (!proto.ParseFromArray(data.data(), static_cast<int>(data.size()))) {
        return; // drop invalid datagram
    }

    if (proto.sender_id().value().size() != 20 || proto.sender_pub_key().value().size() != 32) {
        return; // drop malformed
    }

    PeerId senderId;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.sender_id().value().data()), 20, senderId.value.begin());

    PublicKey senderPubKey;
    std::copy_n(reinterpret_cast<const std::byte*>(proto.sender_pub_key().value().data()), 32, senderPubKey.value.begin());

    // Update routing table with sender
    if (routingTable_) {
        Contact senderContact{senderId, {endpoint}, Timestamp::now()};
        routingTable_->addContact(senderContact);
    }

    // Handle request types
    if (proto.type() == proto::DHTDatagramProto::PING) {
        proto::DHTDatagramProto pong;
        pong.set_type(proto::DHTDatagramProto::PONG);
        pong.mutable_sender_id()->set_value(selfId_.value.data(), 20);
        pong.mutable_sender_pub_key()->set_value(selfPubKey_.value.data(), 32);
        pong.mutable_timestamp()->set_epoch_ms(Timestamp::now().epochMs);

        std::string out;
        pong.SerializeToString(&out);
        if (socket_) {
            (void)socket_->sendTo(
                endpoint,
                std::span<const std::byte>(reinterpret_cast<const std::byte*>(out.data()), out.size())
            );
        }
    } else if (proto.type() == proto::DHTDatagramProto::FIND_NODE && routingTable_ && socket_) {
        if (proto.target_id().value().size() == 20) {
            PeerId target;
            std::copy_n(reinterpret_cast<const std::byte*>(proto.target_id().value().data()), 20, target.value.begin());

            auto closest = routingTable_->findClosest(target, KBucket::K);

            proto::DHTDatagramProto resp;
            resp.set_type(proto::DHTDatagramProto::FIND_NODE_RESP);
            resp.mutable_sender_id()->set_value(selfId_.value.data(), 20);
            resp.mutable_sender_pub_key()->set_value(selfPubKey_.value.data(), 32);
            resp.mutable_timestamp()->set_epoch_ms(Timestamp::now().epochMs);

            for (const auto& c : closest) {
                auto* cp = resp.add_contacts();
                cp->mutable_node_id()->set_value(c.nodeId.value.data(), 20);
                cp->mutable_last_seen()->set_epoch_ms(c.lastSeen.epochMs);
                for (const auto& ep : c.endpoints) {
                    auto* epp = cp->add_endpoints();
                    epp->set_address(ep.address);
                    epp->set_port(ep.port);
                }
            }

            std::string out;
            resp.SerializeToString(&out);
            (void)socket_->sendTo(
                endpoint,
                std::span<const std::byte>(reinterpret_cast<const std::byte*>(out.data()), out.size())
            );
        }
    }
}

Result<void> KademliaProtocol::sendPing(const PeerEndpoint& endpoint) {
    if (!socket_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No datagram socket configured"));
    }

    proto::DHTDatagramProto ping;
    ping.set_type(proto::DHTDatagramProto::PING);
    ping.mutable_sender_id()->set_value(selfId_.value.data(), 20);
    ping.mutable_sender_pub_key()->set_value(selfPubKey_.value.data(), 32);
    ping.mutable_timestamp()->set_epoch_ms(Timestamp::now().epochMs);

    std::string out;
    ping.SerializeToString(&out);
    return socket_->sendTo(
        endpoint,
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(out.data()), out.size())
    );
}

Result<void> KademliaProtocol::sendFindNode(const PeerEndpoint& endpoint, const PeerId& target) {
    if (!socket_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No datagram socket configured"));
    }

    proto::DHTDatagramProto req;
    req.set_type(proto::DHTDatagramProto::FIND_NODE);
    req.mutable_sender_id()->set_value(selfId_.value.data(), 20);
    req.mutable_sender_pub_key()->set_value(selfPubKey_.value.data(), 32);
    req.mutable_target_id()->set_value(target.value.data(), 20);
    req.mutable_timestamp()->set_epoch_ms(Timestamp::now().epochMs);

    std::string out;
    req.SerializeToString(&out);
    return socket_->sendTo(
        endpoint,
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(out.data()), out.size())
    );
}

Result<void> KademliaProtocol::sendStore(const PeerEndpoint& endpoint, const DHTRecord& record) {
    if (!socket_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No datagram socket configured"));
    }

    proto::DHTDatagramProto req;
    req.set_type(proto::DHTDatagramProto::STORE);
    req.mutable_sender_id()->set_value(selfId_.value.data(), 20);
    req.mutable_sender_pub_key()->set_value(selfPubKey_.value.data(), 32);
    req.mutable_timestamp()->set_epoch_ms(Timestamp::now().epochMs);

    auto* recProto = req.mutable_record();
    recProto->mutable_key()->set_value(record.key.value.data(), 20);
    recProto->set_payload(record.payload.data(), record.payload.size());
    recProto->mutable_stored_at()->set_epoch_ms(record.storedAt.epochMs);
    recProto->mutable_expires_at()->set_epoch_ms(record.expiresAt.epochMs);
    recProto->set_publisher_signature(record.publisherSignature.data(), record.publisherSignature.size());

    std::string out;
    req.SerializeToString(&out);
    return socket_->sendTo(
        endpoint,
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(out.data()), out.size())
    );
}

}  // namespace p2p
