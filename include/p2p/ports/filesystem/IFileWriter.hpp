#pragma once

// include/p2p/ports/filesystem/IFileWriter.hpp

#include "p2p/common/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace p2p {

class IFileWriter {
public:
    virtual ~IFileWriter() noexcept = default;

    [[nodiscard]] virtual Result<void> write(std::uint64_t offset, std::span<const std::byte> data) = 0;
    virtual void                       close() = 0;
};

}  // namespace p2p
