#pragma once

// ============================================================
// dht/routing_table.hpp
// Kademlia routing table: 160 K-buckets indexed by XOR distance.
//
// Bucket i covers nodes whose XOR distance to self has its
// highest bit at position i.
//
// Supports:
//   - add_node (with bucket-split logic)
//   - remove_node
//   - find_closest (iterative lookup seed)
//   - refresh stale buckets
//   - node failure handling
// ============================================================

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <vector>

#include "common/types.hpp"
#include "dht/kbucket.hpp"

namespace p2p::dht {

// Callback for when we need to ping a node (eviction check)
using PingCallback = std::function<void(const NodeInfo&)>;

class RoutingTable {
public:
    explicit RoutingTable(const NodeId& self_id,
                          int k = KADEMLIA_K,
                          PingCallback ping_cb = nullptr);

    // ── Mutation ──────────────────────────────────────────────

    // Add or update a node. Returns true if added.
    bool add_node(const NodeInfo& node);

    // Remove a node (dead / evicted)
    void remove_node(const NodeId& id);

    // Notify that a node responded (update last_seen)
    void node_seen(const NodeId& id);

    // Notify that a node failed (increment fail counter)
    void node_failed(const NodeId& id);

    // ── Lookup ────────────────────────────────────────────────

    // Return up to k nodes closest to target (sorted by XOR distance)
    [[nodiscard]] std::vector<NodeInfo> find_closest(const NodeId& target,
                                                      int count = KADEMLIA_K) const;

    // Exact lookup — is this node in our table?
    [[nodiscard]] std::optional<NodeInfo> find(const NodeId& id) const;

    // ── Refresh ───────────────────────────────────────────────

    // Return buckets that haven't been refreshed in 'age'
    [[nodiscard]] std::vector<NodeId> stale_bucket_targets(Duration age) const;

    // Total known nodes
    [[nodiscard]] std::size_t size() const;

    // All known nodes
    [[nodiscard]] std::vector<NodeInfo> all_nodes() const;

    // ── Self ──────────────────────────────────────────────────
    [[nodiscard]] const NodeId& self_id() const noexcept { return self_id_; }

private:
    // Bucket index for a given distance:
    //   bucket[i] holds nodes where the highest set bit of distance is i
    int bucket_index(const NodeId& target_id) const noexcept;

    NodeId                                    self_id_;
    int                                       k_;
    mutable std::shared_mutex                 mutex_;
    std::array<KBucket, KADEMLIA_BITS>         buckets_;
    PingCallback                              ping_cb_;
};

} // namespace p2p::dht
