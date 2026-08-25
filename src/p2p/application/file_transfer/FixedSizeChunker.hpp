#pragma once

// src/p2p/application/file_transfer/FixedSizeChunker.hpp

#include "p2p/domain/file_transfer/IChunker.hpp"

namespace p2p {

class FixedSizeChunker : public IChunker {
public:
    explicit FixedSizeChunker(std::uint32_t chunkSize = 64 * 1024) noexcept
        : chunkSize_{chunkSize} {}

    [[nodiscard]] std::uint32_t                  chunkCount(std::uint64_t fileSize) const noexcept override;
    [[nodiscard]] std::uint32_t                  chunkSize() const noexcept override { return chunkSize_; }
    [[nodiscard]] Result<std::vector<std::byte>> readChunk(IFileReader& reader, std::uint32_t index) override;

private:
    std::uint32_t chunkSize_{64 * 1024}; // 64 KiB default chunk
};

class AdaptiveChunker : public IChunker {
public:
    AdaptiveChunker() = default;

    [[nodiscard]] std::uint32_t                  chunkCount(std::uint64_t fileSize) const noexcept override;
    [[nodiscard]] std::uint32_t                  chunkSize() const noexcept override { return 128 * 1024; }
    [[nodiscard]] Result<std::vector<std::byte>> readChunk(IFileReader& reader, std::uint32_t index) override;
};

}  // namespace p2p
