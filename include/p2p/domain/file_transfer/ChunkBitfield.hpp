#pragma once

// include/p2p/domain/file_transfer/ChunkBitfield.hpp
// Bitmap of received/acknowledged file chunks for resumable transfer.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace p2p {

class ChunkBitfield {
public:
    explicit ChunkBitfield(std::uint32_t totalChunks = 0) noexcept;

    void markReceived(std::uint32_t index) noexcept;
    [[nodiscard]] bool isReceived(std::uint32_t index) const noexcept;
    [[nodiscard]] std::uint32_t countReceived() const noexcept;
    [[nodiscard]] std::uint32_t totalChunks() const noexcept { return totalChunks_; }
    [[nodiscard]] bool isAllReceived() const noexcept;

    [[nodiscard]] std::vector<std::byte> serialize() const;
    void deserialize(std::span<const std::byte> data, std::uint32_t totalChunks);

    bool operator==(const ChunkBitfield& other) const noexcept = default;

private:
    std::uint32_t          totalChunks_{0};
    std::vector<std::byte> bitmap_;
};

}  // namespace p2p
