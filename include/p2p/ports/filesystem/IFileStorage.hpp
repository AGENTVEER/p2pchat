#pragma once

// include/p2p/ports/filesystem/IFileStorage.hpp

#include "p2p/common/Result.hpp"
#include "p2p/ports/filesystem/IFileReader.hpp"
#include "p2p/ports/filesystem/IFileWriter.hpp"

#include <memory>
#include <string>

namespace p2p {

class IFileStorage {
public:
    virtual ~IFileStorage() noexcept = default;

    [[nodiscard]] virtual Result<std::unique_ptr<IFileReader>> openRead(const std::string& path) = 0;
    [[nodiscard]] virtual Result<std::unique_ptr<IFileWriter>> openWrite(const std::string& path) = 0;
};

class IFileManager {
public:
    virtual ~IFileManager() noexcept = default;

    [[nodiscard]] virtual Result<void> deleteFile(const std::string& path) = 0;
    [[nodiscard]] virtual bool         exists(const std::string& path) = 0;
    [[nodiscard]] virtual Result<std::uint64_t> fileSize(const std::string& path) = 0;
};

}  // namespace p2p
