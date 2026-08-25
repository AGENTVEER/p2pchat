// src/p2p/application/file_transfer/FixedSizeChunker.cpp

#include "p2p/application/file_transfer/FixedSizeChunker.hpp"
#include "p2p/common/Error.hpp"

namespace p2p {

std::uint32_t FixedSizeChunker::chunkCount(std::uint64_t fileSize) const noexcept {
    if (fileSize == 0) return 0;
    return static_cast<std::uint32_t>((fileSize + chunkSize_ - 1) / chunkSize_);
}

Result<std::vector<std::byte>> FixedSizeChunker::readChunk(IFileReader& reader, std::uint32_t index) {
    const std::uint64_t offset = static_cast<std::uint64_t>(index) * chunkSize_;
    if (offset >= reader.size()) {
        return std::unexpected(Error::make(ErrorCode::InvalidArgument, "Chunk offset beyond file size"));
    }

    const std::uint64_t remaining = reader.size() - offset;
    const std::uint32_t toRead = static_cast<std::uint32_t>(std::min(static_cast<std::uint64_t>(chunkSize_), remaining));
    return reader.read(offset, toRead);
}

// Adaptive Chunker implementation
std::uint32_t AdaptiveChunker::chunkCount(std::uint64_t fileSize) const noexcept {
    std::uint32_t cSize = 64 * 1024;
    if (fileSize > 100 * 1024 * 1024) cSize = 256 * 1024; // 256 KiB for >100MB
    else if (fileSize > 10 * 1024 * 1024) cSize = 128 * 1024; // 128 KiB for >10MB
    return static_cast<std::uint32_t>((fileSize + cSize - 1) / cSize);
}

Result<std::vector<std::byte>> AdaptiveChunker::readChunk(IFileReader& reader, std::uint32_t index) {
    std::uint32_t cSize = 64 * 1024;
    if (reader.size() > 100 * 1024 * 1024) cSize = 256 * 1024;
    else if (reader.size() > 10 * 1024 * 1024) cSize = 128 * 1024;

    const std::uint64_t offset = static_cast<std::uint64_t>(index) * cSize;
    if (offset >= reader.size()) {
        return std::unexpected(Error::make(ErrorCode::InvalidArgument, "Chunk offset beyond file size"));
    }

    const std::uint64_t remaining = reader.size() - offset;
    const std::uint32_t toRead = static_cast<std::uint32_t>(std::min(static_cast<std::uint64_t>(cSize), remaining));
    return reader.read(offset, toRead);
}

}  // namespace p2p
