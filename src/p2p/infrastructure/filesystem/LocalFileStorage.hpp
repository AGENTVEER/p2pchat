#pragma once

// src/p2p/infrastructure/filesystem/LocalFileStorage.hpp

#include "p2p/ports/filesystem/IFileManager.hpp"
#include "p2p/ports/filesystem/IFileReader.hpp"
#include "p2p/ports/filesystem/IFileStorage.hpp"
#include "p2p/ports/filesystem/IFileWriter.hpp"

#include <filesystem>
#include <fstream>
#include <mutex>

namespace p2p {

class LocalFileReader : public IFileReader {
public:
    explicit LocalFileReader(std::string path);
    ~LocalFileReader() override;

    [[nodiscard]] Result<std::vector<std::byte>> read(std::uint64_t offset, std::uint32_t size) override;
    [[nodiscard]] std::uint64_t                  size() const override { return size_; }

private:
    std::string           path_;
    mutable std::ifstream stream_;
    std::uint64_t         size_{0};
    mutable std::mutex    mutex_;
};

class LocalFileWriter : public IFileWriter {
public:
    explicit LocalFileWriter(std::string path);
    ~LocalFileWriter() override;

    [[nodiscard]] Result<void> write(std::uint64_t offset, std::span<const std::byte> data) override;
    void                       close() override;

private:
    std::string           path_;
    mutable std::ofstream stream_;
    mutable std::mutex    mutex_;
};

class LocalFileStorage : public IFileStorage, public IFileManager {
public:
    explicit LocalFileStorage(std::string storageRoot = ".") noexcept
        : storageRoot_{std::move(storageRoot)} {}

    [[nodiscard]] Result<std::unique_ptr<IFileReader>> openRead(const std::string& path) override;
    [[nodiscard]] Result<std::unique_ptr<IFileWriter>> openWrite(const std::string& path) override;

    [[nodiscard]] Result<void>          deleteFile(const std::string& path) override;
    [[nodiscard]] bool                  exists(const std::string& path) override;
    [[nodiscard]] Result<std::uint64_t> fileSize(const std::string& path) override;

    [[nodiscard]] Result<std::string> sanitizePath(const std::string& rawPath) const;

private:
    std::string storageRoot_;
};

}  // namespace p2p
