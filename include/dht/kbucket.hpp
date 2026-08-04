#pragma once

// ============================================================
// dht/kbucket.hpp
// Kademlia K-bucket implementation
//
// Each bucket covers a portion of the 160-bit ID space.
// When full (K peers), new contacts trigger eviction policy:
//   1. Ping the oldest contact
//   2. If it responds, drop the new contact
//   3. If it doesn't respond, replace it
// ============================================================

#include <chrono>
#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

#include "common/types.hpp"

namespace p2p::dht {

// ── Entry in a K-bucket ───────────────────────────────────────
struct BucketEntry {
    NodeInfo  node;
    TimePoint last_seen{};
    uint32_t  fail_count{0};

    bool operator==(const NodeId& id) const noexcept {
        return node.id == id;
    }
};

// ── K-Bucket ──────────────────────────────────────────────────
class KBucket {
public:
    explicit KBucket(int k = KADEMLIA_K);

    // Returns true if added/updated, false if bucket full (eviction needed)
    bool add(const NodeInfo& node);

    // Update last_seen for an existing node; returns true if found
    bool touch(const NodeId& id);

    // Remove a node (used when eviction occurs)
    void remove(const NodeId& id);

    // Replacement cache: candidates if a live node dies
    void add_replacement(const NodeInfo& node);

    // Promote the best replacement when a slot opens
    std::optional<NodeInfo> promote_replacement();

    // Mark a node as failed (increment fail_count)
    void mark_failed(const NodeId& id);

    // Get the least-recently-seen node for ping (eviction candidate)
    std::optional<NodeInfo> get_lrs() const;

    // Get all nodes
    [[nodiscard]] std::vector<NodeInfo> nodes() const;

    // Node count
    [[nodiscard]] std::size_t size()     const noexcept { return entries_.size(); }
    [[nodiscard]] bool        is_full()  const noexcept { return entries_.size() >= static_cast<std::size_t>(k_); }
    [[nodiscard]] bool        is_empty() const noexcept { return entries_.empty(); }

    // When was this bucket last refreshed?
    [[nodiscard]] TimePoint last_refresh() const noexcept { return last_refresh_; }
    void touch_refresh() { last_refresh_ = now(); }

    // Find a node
    [[nodiscard]] std::optional<NodeInfo> find(const NodeId& id) const;

private:
    int                    k_;
    std::deque<BucketEntry> entries_;      // front = most recent
    std::deque<BucketEntry> replacements_; // candidates if entry leaves
    TimePoint              last_refresh_{};
    static constexpr int   MAX_REPLACEMENTS = KADEMLIA_K;
};

} // namespace p2p::dht
