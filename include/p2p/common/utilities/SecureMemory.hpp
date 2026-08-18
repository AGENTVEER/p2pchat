#pragma once

#include <vector>
#include <cstdint>
#include <span>
#include <cstring>

namespace p2p::common {

class SecureMemory {
public:
    static void wipe(void* ptr, size_t len) noexcept {
        if (ptr == nullptr || len == 0) return;
        volatile uint8_t* p = static_cast<volatile uint8_t*>(ptr);
        while (len--) {
            *p++ = 0;
        }
    }

    template <typename T>
    static void wipe(std::vector<T>& vec) noexcept {
        if (!vec.empty()) {
            wipe(vec.data(), vec.size() * sizeof(T));
        }
    }
};

// SecureRAIIBuffer automatically zeros memory upon destruction
class SecureBuffer {
public:
    SecureBuffer() = default;
    explicit SecureBuffer(size_t size) : data_(size, 0) {}
    SecureBuffer(const uint8_t* src, size_t size) : data_(src, src + size) {}
    
    ~SecureBuffer() {
        SecureMemory::wipe(data_);
    }

    SecureBuffer(const SecureBuffer&) = delete;
    SecureBuffer& operator=(const SecureBuffer&) = delete;

    SecureBuffer(SecureBuffer&& other) noexcept : data_(std::move(other.data_)) {}
    SecureBuffer& operator=(SecureBuffer&& other) noexcept {
        if (this != &other) {
            SecureMemory::wipe(data_);
            data_ = std::move(other.data_);
        }
        return *this;
    }

    [[nodiscard]] uint8_t* data() noexcept { return data_.data(); }
    [[nodiscard]] const uint8_t* data() const noexcept { return data_.data(); }
    [[nodiscard]] size_t size() const noexcept { return data_.size(); }
    [[nodiscard]] bool empty() const noexcept { return data_.empty(); }

    [[nodiscard]] std::span<const uint8_t> span() const noexcept { return {data_.data(), data_.size()}; }

private:
    std::vector<uint8_t> data_;
};

} // namespace p2p::common
