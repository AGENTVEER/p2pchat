#pragma once

// include/p2p/domain/file_transfer/FileChunk.hpp

#include "p2p/common/valueobjects/TransferId.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace p2p {

struct FileChunk {
    TransferId             transferId;
    std::uint32_t          index{0};
    std::vector<std::byte> data;
    std::string            sha256;

    FileChunk() noexcept = default;
    FileChunk(TransferId tId, std::uint32_t idx, std::vector<std::byte> d, std::string hash = {})
        : transferId{std::move(tId)}, index{idx}, data{std::move(d)}, sha256{std::move(hash)} {}

    bool operator==(const FileChunk&) const noexcept = default;
};

}  // namespace p2p
