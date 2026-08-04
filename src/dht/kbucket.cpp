// ============================================================
// dht/kbucket.cpp
// K-Bucket implementation
// ============================================================

#include "dht/kbucket.hpp"

#include <algorithm>
#include <iterator>

namespace p2p::dht {

KBucket::KBucket(int k) : k_(k) {
    last_refresh_ = now();
}

// ── add ───────────────────────────────────────────────────────
bool KBucket::add(const NodeInfo& node) {
    // If already present, move to front (most recently seen)
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->node.id == node.id) {
            BucketEntry entry = *it;
            entry.node      = node;
            entry.last_seen = now();
            entry.fail_count = 0;
            entries_.erase(it);
            entries_.push_front(std::move(entry));
            return true;
        }
    }

    if (!is_full()) {
        BucketEntry e;
        e.node      = node;
        e.last_seen = now();
        e.fail_count = 0;
        entries_.push_front(std::move(e));
        return true;
    }

    // Bucket full — caller must decide on eviction
    return false;
}

// ── touch ─────────────────────────────────────────────────────
bool KBucket::touch(const NodeId& id) {
    for (auto& e : entries_) {
        if (e.node.id == id) {
            e.last_seen  = now();
            e.fail_count = 0;
            return true;
        }
    }
    return false;
}

// ── remove ────────────────────────────────────────────────────
void KBucket::remove(const NodeId& id) {
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
        [&id](const BucketEntry& e) { return e.node.id == id; }),
        entries_.end());
}

// ── add_replacement ───────────────────────────────────────────
void KBucket::add_replacement(const NodeInfo& node) {
    // Evict the oldest replacement if cache is full
    if (static_cast<int>(replacements_.size()) >= MAX_REPLACEMENTS) {
        replacements_.pop_back();
    }
    BucketEntry e;
    e.node      = node;
    e.last_seen = now();
    replacements_.push_front(std::move(e));
}

// ── promote_replacement ───────────────────────────────────────
std::optional<NodeInfo> KBucket::promote_replacement() {
    if (replacements_.empty()) return std::nullopt;
    auto node = replacements_.front().node;
    replacements_.pop_front();
    return node;
}

// ── mark_failed ───────────────────────────────────────────────
void KBucket::mark_failed(const NodeId& id) {
    for (auto& e : entries_) {
        if (e.node.id == id) {
            ++e.fail_count;
            return;
        }
    }
}

// ── get_lrs (least recently seen) ─────────────────────────────
std::optional<NodeInfo> KBucket::get_lrs() const {
    if (entries_.empty()) return std::nullopt;
    // entries_ is ordered most-recent first, so back() is LRS
    return entries_.back().node;
}

// ── nodes ─────────────────────────────────────────────────────
std::vector<NodeInfo> KBucket::nodes() const {
    std::vector<NodeInfo> result;
    result.reserve(entries_.size());
    for (auto& e : entries_) {
        result.push_back(e.node);
    }
    return result;
}

// ── find ──────────────────────────────────────────────────────
std::optional<NodeInfo> KBucket::find(const NodeId& id) const {
    for (auto& e : entries_) {
        if (e.node.id == id) return e.node;
    }
    return std::nullopt;
}

} // namespace p2p::dht
