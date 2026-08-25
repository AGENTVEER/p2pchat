// src/p2p/application/dht/KademliaService.cpp

#include "p2p/application/dht/KademliaService.hpp"
#include "p2p/common/Error.hpp"
#include "p2p/infrastructure/serialization/ProtoConverter.hpp"

namespace p2p {

KademliaService::KademliaService(
    PeerId                           selfId,
    std::shared_ptr<RoutingTable>     routingTable,
    std::shared_ptr<DHTStorage>       storage,
    std::shared_ptr<LookupService>    lookupService,
    std::shared_ptr<KademliaProtocol> protocol,
    std::shared_ptr<IPeerRepository>  peerRepo) noexcept
    : selfId_{std::move(selfId)},
      routingTable_{std::move(routingTable)},
      storage_{std::move(storage)},
      lookupService_{std::move(lookupService)},
      protocol_{std::move(protocol)},
      peerRepo_{std::move(peerRepo)} {}

Result<void> KademliaService::joinNetwork(const PeerEndpoint& bootstrap) {
    if (!protocol_) {
        return std::unexpected(Error::make(ErrorCode::InvalidState, "No Kademlia protocol"));
    }

    // Ping bootstrap node to discover its nodeId and seed routing table
    auto pingRes = protocol_->sendPing(bootstrap);
    if (!pingRes.has_value()) return pingRes;

    // Trigger self-lookup to populate initial routing table buckets
    return protocol_->sendFindNode(bootstrap, selfId_);
}

Result<PeerRecord> KademliaService::findPeer(const PeerId& peerId) {
    // 1. Check local peer repository first
    if (peerRepo_) {
        auto rec = peerRepo_->getById(peerId);
        if (rec.has_value()) {
            return rec;
        }
    }

    // 2. Check DHT storage
    if (storage_) {
        auto dhtRes = storage_->get(peerId);
        if (dhtRes.has_value()) {
            auto rec = ProtoConverter::deserializePeerRecord(dhtRes->payload);
            if (rec.has_value()) {
                if (peerRepo_) (void)peerRepo_->save(*rec);
                return rec;
            }
        }
    }

    // 3. Fallback: iterative Kademlia lookup
    if (lookupService_) {
        auto contactsRes = lookupService_->lookup(peerId);
        if (contactsRes.has_value() && !contactsRes->empty()) {
            for (const auto& c : *contactsRes) {
                if (c.nodeId == peerId) {
                    PeerRecord rec;
                    rec.peerId = c.nodeId;
                    rec.endpoints = c.endpoints;
                    rec.lastSeen = c.lastSeen;
                    return rec;
                }
            }
        }
    }

    return std::unexpected(Error::make(ErrorCode::NotFound, "Peer not found in DHT overlay"));
}

Result<void> KademliaService::storePeer(const PeerRecord& record) {
    if (peerRepo_) {
        (void)peerRepo_->save(record);
    }

    if (storage_) {
        auto payloadRes = ProtoConverter::serializePeerRecord(record);
        if (!payloadRes.has_value()) return std::unexpected(payloadRes.error());

        DHTRecord rec;
        rec.key = record.peerId;
        rec.payload = std::move(*payloadRes);
        rec.storedAt = Timestamp::now();
        rec.expiresAt = Timestamp{Timestamp::now().epochMs + 24 * 3600 * 1000LL}; // 24h TTL

        return storage_->put(rec, selfId_);
    }

    return {};
}

}  // namespace p2p
