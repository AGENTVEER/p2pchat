// src/p2p/domain/file_transfer/ChunkBitfield.cpp

#include "p2p/domain/file_transfer/ChunkBitfield.hpp"

#include <algorithm>

namespace p2p {

ChunkBitfield::ChunkBitfield(std::uint32_t totalChunks) noexcept
    : totalChunks_{totalChunks} {
    if (totalChunks_ > 0) {
        const std::size_t numBytes = (totalChunks_ + 7) / 8;
        bitmap_.assign(numBytes, std::byte{0});
    }
}

void ChunkBitfield::markReceived(std::uint32_t index) noexcept {
    if (index >= totalChunks_) return;
    const std::size_t byteIdx = index / 8;
    const std::uint8_t bitIdx  = static_cast<std::uint8_t>(index % 8);
    if (byteIdx < bitmap_.size()) {
        bitmap_[byteIdx] |= static_cast<std::byte>(1 << bitIdx);
    }
}

bool ChunkBitfield::isReceived(std::uint32_t index) const noexcept {
    if (index >= totalChunks_) return false;
    const std::size_t byteIdx = index / 8;
    const std::uint8_t bitIdx  = static_cast<std::uint8_t>(index % 8);
    if (byteIdx >= bitmap_.size()) return false;
    return (static_cast<std::uint8_t>(bitmap_[byteIdx]) & (1 << bitIdx)) != 0;
}

std::uint32_t ChunkBitfield::countReceived() const noexcept {
    std::uint32_t count = 0;
    for (std::uint32_t i = 0; i < totalChunks_; ++i) {
        if (isReceived(i)) {
            ++count;
        }
    }
    return count;
}

bool ChunkBitfield::isAllReceived() const noexcept {
    if (totalChunks_ == 0) return true;
    return countReceived() == totalChunks_;
}

std::vector<std::byte> ChunkBitfield::serialize() const {
    return bitmap_;
}

void ChunkBitfield::deserialize(std::span<const std::byte> data, std::uint32_t totalChunks) {
    totalChunks_ = totalChunks;
    const std::size_t expectedBytes = (totalChunks_ + 7) / 8;
    bitmap_.assign(data.begin(), data.begin() + std::min(data.size(), expectedBytes));
    if (bitmap_.size() < expectedBytes) {
        bitmap_.resize(expectedBytes, std::byte{0});
    }
}

}  // namespace p2p
