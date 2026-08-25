#pragma once

// include/p2p/ports/filesystem/IFileReader.hpp

#include "p2p/common/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace p2p {

class IFileReader {
public:
    virtual ~IFileReader() noexcept = default;

    [[nodiscard]] virtual Result<std::vector<std::byte>> read(std::uint64_t offset, std::uint32_t size) = 0;
    [[nodiscard]] virtual std::uint64_t                  size() const = 0;
};

}  // namespace p2p
