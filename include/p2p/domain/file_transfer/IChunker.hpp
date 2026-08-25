#pragma once

// include/p2p/domain/file_transfer/IChunker.hpp

#include "p2p/common/Result.hpp"
#include "p2p/ports/filesystem/IFileReader.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace p2p {

class IChunker {
public:
    virtual ~IChunker() noexcept = default;

    [[nodiscard]] virtual std::uint32_t                  chunkCount(std::uint64_t fileSize) const noexcept = 0;
    [[nodiscard]] virtual std::uint32_t                  chunkSize() const noexcept = 0;
    [[nodiscard]] virtual Result<std::vector<std::byte>> readChunk(IFileReader& reader, std::uint32_t index) = 0;
};

}  // namespace p2p
