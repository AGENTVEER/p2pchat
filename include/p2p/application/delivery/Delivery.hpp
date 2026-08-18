#pragma once

#include "p2p/domain/delivery/Delivery.hpp"
#include "p2p/domain/messaging/Messaging.hpp"
#include "p2p/networking/connection/ConnectionManager.hpp"
#include "p2p/persistence/repositories/Repositories.hpp"
#include "p2p/common/result/Result.hpp"
#include <memory>
#include <mutex>
#include <unordered_map>

namespace p2p::application {

class IDeliveryStrategy {
public:
    virtual ~IDeliveryStrategy() = default;
    virtual bool isAvailable(const common::PeerId& peerId) = 0;
    virtual common::Result<void> deliver(const domain::MessageEnvelope& envelope, const common::PeerId& peerId) = 0;
};

class DirectDeliveryStrategy : public IDeliveryStrategy {
public:
    explicit DirectDeliveryStrategy(std::shared_ptr<networking::ConnectionManager> cm) : cm_(std::move(cm)) {}

    bool isAvailable(const common::PeerId& peerId) override {
        return cm_->isConnected(peerId);
    }

    common::Result<void> deliver(const domain::MessageEnvelope& envelope, const common::PeerId& peerId) override {
        networking::Frame frame;
        frame.header.type = envelope.type;
        frame.payload = envelope.payload;
        return cm_->send(peerId, frame);
    }

private:
    std::shared_ptr<networking::ConnectionManager> cm_;
};

class RelayDeliveryStrategy : public IDeliveryStrategy {
public:
    explicit RelayDeliveryStrategy(std::shared_ptr<networking::ConnectionManager> cm) : cm_(std::move(cm)) {}

    bool isAvailable(const common::PeerId& /*peerId*/) override {
        return false; // No relay node currently active
    }

    common::Result<void> deliver(const domain::MessageEnvelope& /*envelope*/, const common::PeerId& /*peerId*/) override {
        return common::Error(common::ErrorCode::NetworkError, "Relay routing unavailable");
    }

private:
    std::shared_ptr<networking::ConnectionManager> cm_;
};

class DeliveryTracker {
public:
    void track(const common::MessageId& msgId, const std::vector<common::PeerId>& targets) {
        std::lock_guard<std::mutex> lock(mutex_);
        records_.emplace(msgId, domain::DeliveryRecord(msgId, targets));
    }

    void ack(const common::MessageId& msgId, const common::PeerId& peerId, common::AckType type) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = records_.find(msgId);
        if (it != records_.end()) {
            auto nextState = (type == common::AckType::Delivered) ? common::DeliveryState::Delivered : common::DeliveryState::Read;
            it->second.transition(peerId, nextState);
        }
    }

    void timeout(const common::MessageId& msgId, const common::PeerId& peerId) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = records_.find(msgId);
        if (it != records_.end()) {
            it->second.transition(peerId, common::DeliveryState::Failed);
        }
    }

    common::Result<domain::DeliveryRecord> getRecord(const common::MessageId& msgId) const {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = records_.find(msgId);
        if (it == records_.end()) {
            return common::Error(common::ErrorCode::NotFound, "DeliveryRecord not found");
        }
        return it->second;
    }

private:
    mutable std::mutex mutex_;
    std::unordered_map<common::MessageId, domain::DeliveryRecord> records_;
};

class DeliveryRouter {
public:
    DeliveryRouter(std::shared_ptr<networking::ConnectionManager> cm,
                   std::shared_ptr<IDeliveryStrategy> directStrategy,
                   std::shared_ptr<IDeliveryStrategy> relayStrategy,
                   std::shared_ptr<persistence::IOfflineMessageStore> offlineStore)
        : cm_(std::move(cm)),
          directStrategy_(std::move(directStrategy)),
          relayStrategy_(std::move(relayStrategy)),
          offlineStore_(std::move(offlineStore)) {}

    common::Result<void> route(const domain::MessageEnvelope& envelope, const common::PeerId& peerId) {
        if (directStrategy_->isAvailable(peerId)) {
            return directStrategy_->deliver(envelope, peerId);
        }
        if (relayStrategy_->isAvailable(peerId)) {
            return relayStrategy_->deliver(envelope, peerId);
        }
        // If unreachable, queue in offline store
        return offlineStore_->store(envelope, peerId);
    }

    void drainOfflineStore(const common::PeerId& peerId) {
        auto messagesRes = offlineStore_->retrieve(peerId);
        if (messagesRes.isOk()) {
            for (const auto& env : messagesRes.value()) {
                if (directStrategy_->isAvailable(peerId)) {
                    directStrategy_->deliver(env, peerId);
                }
            }
            offlineStore_->deleteForPeer(peerId);
        }
    }

private:
    std::shared_ptr<networking::ConnectionManager> cm_;
    std::shared_ptr<IDeliveryStrategy> directStrategy_;
    std::shared_ptr<IDeliveryStrategy> relayStrategy_;
    std::shared_ptr<persistence::IOfflineMessageStore> offlineStore_;
};

class IDeliveryManager {
public:
    virtual ~IDeliveryManager() = default;
    virtual common::Result<void> deliver(const domain::MessageEnvelope& envelope, const std::vector<common::PeerId>& targets) = 0;
    virtual void handleAck(const domain::Ack& ack) = 0;
    virtual void onPeerConnected(const common::PeerId& peerId) = 0;
};

class DeliveryManager : public IDeliveryManager {
public:
    DeliveryManager(std::shared_ptr<DeliveryTracker> tracker,
                    std::shared_ptr<DeliveryRouter> router)
        : tracker_(std::move(tracker)), router_(std::move(router)) {}

    common::Result<void> deliver(const domain::MessageEnvelope& envelope, const std::vector<common::PeerId>& targets) override {
        tracker_->track(envelope.messageId, targets);

        for (const auto& peerId : targets) {
            auto res = router_->route(envelope, peerId);
            if (!res.isOk()) {
                tracker_->timeout(envelope.messageId, peerId);
            }
        }
        return common::Result<void>::ok();
    }

    void handleAck(const domain::Ack& ack) override {
        tracker_->ack(ack.messageId, ack.sender, ack.ackType);
    }

    void onPeerConnected(const common::PeerId& peerId) override {
        router_->drainOfflineStore(peerId);
    }

private:
    std::shared_ptr<DeliveryTracker> tracker_;
    std::shared_ptr<DeliveryRouter> router_;
};

} // namespace p2p::application
