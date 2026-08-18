#pragma once

#include <string>
#include <vector>
#include <span>
#include <cstdint>
#include <format>
#include <stdexcept>

namespace p2p::common {

class Hex {
public:
    [[nodiscard]] static std::string encode(std::span<const uint8_t> bytes) {
        std::string hex;
        hex.reserve(bytes.size() * 2);
        for (const uint8_t b : bytes) {
            hex += std::format("{:02x}", b);
        }
        return hex;
    }

    [[nodiscard]] static std::vector<uint8_t> decode(std::string_view hex) {
        if (hex.length() % 2 != 0) {
            throw std::invalid_argument("Hex string length must be even");
        }
        std::vector<uint8_t> bytes;
        bytes.reserve(hex.length() / 2);
        for (size_t i = 0; i < hex.length(); i += 2) {
            const auto high = charToNibble(hex[i]);
            const auto low = charToNibble(hex[i + 1]);
            bytes.push_back(static_cast<uint8_t>((high << 4) | low));
        }
        return bytes;
    }

private:
    [[nodiscard]] static uint8_t charToNibble(char c) {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
        throw std::invalid_argument("Invalid hex character");
    }
};

} // namespace p2p::common
