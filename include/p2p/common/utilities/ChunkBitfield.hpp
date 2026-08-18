#pragma once

#include <vector>
#include <cstdint>
#include <span>
#include <algorithm>

namespace p2p::common {

class ChunkBitfield {
public:
    ChunkBitfield() = default;

    explicit ChunkBitfield(uint32_t totalChunks) 
        : totalChunks_(totalChunks), 
          bitmap_((totalChunks + 7) / 8, 0) {}

    void markReceived(uint32_t index) {
        if (index >= totalChunks_) return;
        bitmap_[index / 8] |= static_cast<uint8_t>(1 << (index % 8));
    }

    [[nodiscard]] bool isReceived(uint32_t index) const noexcept {
        if (index >= totalChunks_) return false;
        return (bitmap_[index / 8] & (1 << (index % 8))) != 0;
    }

    [[nodiscard]] uint32_t countReceived() const noexcept {
        uint32_t count = 0;
        for (uint32_t i = 0; i < totalChunks_; ++i) {
            if (isReceived(i)) ++count;
        }
        return count;
    }

    [[nodiscard]] bool isComplete() const noexcept {
        return countReceived() == totalChunks_;
    }

    [[nodiscard]] uint32_t totalChunks() const noexcept {
        return totalChunks_;
    }

    [[nodiscard]] std::vector<uint8_t> serialize() const {
        return bitmap_;
    }

    void deserialize(std::span<const uint8_t> data, uint32_t totalChunks) {
        totalChunks_ = totalChunks;
        bitmap_.assign(data.begin(), data.end());
        bitmap_.resize((totalChunks + 7) / 8, 0);
    }

private:
    uint32_t totalChunks_{0};
    std::vector<uint8_t> bitmap_{};
};

} // namespace p2p::common
