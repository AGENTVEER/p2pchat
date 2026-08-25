// src/p2p/infrastructure/filesystem/LocalFileStorage.cpp

#include "p2p/infrastructure/filesystem/LocalFileStorage.hpp"
#include "p2p/common/Error.hpp"

#include <system_error>

namespace p2p {

// ── LocalFileReader ─────────────────────────────────────────────────────────

LocalFileReader::LocalFileReader(std::string path)
    : path_{std::move(path)}, stream_{path_, std::ios::binary} {
    if (stream_.is_open()) {
        stream_.seekg(0, std::ios::end);
        size_ = static_cast<std::uint64_t>(stream_.tellg());
        stream_.seekg(0, std::ios::beg);
    }
}

LocalFileReader::~LocalFileReader() {
    if (stream_.is_open()) stream_.close();
}

Result<std::vector<std::byte>> LocalFileReader::read(std::uint64_t offset, std::uint32_t size) {
    std::lock_guard lock(mutex_);
    if (!stream_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::FileReadFailed, "File not open for reading"));
    }

    stream_.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    std::vector<std::byte> buf(size);
    stream_.read(reinterpret_cast<char*>(buf.data()), size);
    std::size_t gcount = static_cast<std::size_t>(stream_.gcount());
    buf.resize(gcount);
    return buf;
}

// ── LocalFileWriter ─────────────────────────────────────────────────────────

LocalFileWriter::LocalFileWriter(std::string path)
    : path_{std::move(path)}, stream_{path_, std::ios::binary | std::ios::in | std::ios::out} {
    if (!stream_.is_open()) {
        // Create file if it doesn't exist
        stream_.open(path_, std::ios::binary | std::ios::out | std::ios::trunc);
    }
}

LocalFileWriter::~LocalFileWriter() {
    close();
}

Result<void> LocalFileWriter::write(std::uint64_t offset, std::span<const std::byte> data) {
    std::lock_guard lock(mutex_);
    if (!stream_.is_open()) {
        return std::unexpected(Error::make(ErrorCode::FileWriteFailed, "File not open for writing"));
    }

    stream_.seekp(static_cast<std::streamoff>(offset), std::ios::beg);
    stream_.write(reinterpret_cast<const char*>(data.data()), data.size());
    stream_.flush();
    if (!stream_.good()) {
        return std::unexpected(Error::make(ErrorCode::FileWriteFailed, "Stream write failed"));
    }
    return {};
}

void LocalFileWriter::close() {
    std::lock_guard lock(mutex_);
    if (stream_.is_open()) {
        stream_.close();
    }
}

// ── LocalFileStorage ────────────────────────────────────────────────────────

Result<std::string> LocalFileStorage::sanitizePath(const std::string& rawPath) const {
    std::filesystem::path p{rawPath};
    std::string filename = p.filename().string();

    // Check for directory traversal attempts
    if (rawPath.find("..") != std::string::npos || filename.empty() || filename == "." || filename == "..") {
        return std::unexpected(Error::make(ErrorCode::PathTraversal, "Potential path traversal attempt in filename: " + rawPath));
    }

    std::filesystem::path root{storageRoot_};
    std::filesystem::path target = root / filename;
    return target.string();
}

Result<std::unique_ptr<IFileReader>> LocalFileStorage::openRead(const std::string& path) {
    auto safePathRes = sanitizePath(path);
    std::string targetPath = safePathRes.has_value() ? *safePathRes : path;

    if (!std::filesystem::exists(targetPath)) {
        return std::unexpected(Error::make(ErrorCode::FileNotFound, "File not found: " + targetPath));
    }

    auto reader = std::make_unique<LocalFileReader>(targetPath);
    return reader;
}

Result<std::unique_ptr<IFileWriter>> LocalFileStorage::openWrite(const std::string& path) {
    auto safePathRes = sanitizePath(path);
    if (!safePathRes.has_value()) {
        return std::unexpected(safePathRes.error());
    }

    // Ensure parent directory exists
    std::filesystem::path p{*safePathRes};
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    return std::make_unique<LocalFileWriter>(*safePathRes);
}

Result<void> LocalFileStorage::deleteFile(const std::string& path) {
    auto safePathRes = sanitizePath(path);
    std::string targetPath = safePathRes.has_value() ? *safePathRes : path;

    std::error_code ec;
    std::filesystem::remove(targetPath, ec);
    if (ec) {
        return std::unexpected(Error::make(ErrorCode::PersistenceFailure, ec.message()));
    }
    return {};
}

bool LocalFileStorage::exists(const std::string& path) {
    auto safePathRes = sanitizePath(path);
    std::string targetPath = safePathRes.has_value() ? *safePathRes : path;
    return std::filesystem::exists(targetPath);
}

Result<std::uint64_t> LocalFileStorage::fileSize(const std::string& path) {
    auto safePathRes = sanitizePath(path);
    std::string targetPath = safePathRes.has_value() ? *safePathRes : path;

    std::error_code ec;
    auto s = std::filesystem::file_size(targetPath, ec);
    if (ec) {
        return std::unexpected(Error::make(ErrorCode::FileNotFound, ec.message()));
    }
    return static_cast<std::uint64_t>(s);
}

}  // namespace p2p
