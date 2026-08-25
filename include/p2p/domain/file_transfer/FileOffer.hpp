#pragma once

// include/p2p/domain/file_transfer/FileOffer.hpp

#include "p2p/common/valueobjects/TransferId.hpp"

#include <cstdint>
#include <string>

namespace p2p {

struct FileOffer {
    TransferId    transferId;
    std::string   fileName;
    std::uint64_t fileSize{0};
    std::uint32_t totalChunks{0};
    std::string   sha256;

    FileOffer() noexcept = default;
    FileOffer(TransferId tId, std::string fn, std::uint64_t fs, std::uint32_t tc, std::string hash)
        : transferId{std::move(tId)}, fileName{std::move(fn)}, fileSize{fs}, totalChunks{tc}, sha256{std::move(hash)} {}

    bool operator==(const FileOffer&) const noexcept = default;
};

}  // namespace p2p
