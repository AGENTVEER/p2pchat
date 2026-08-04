// ============================================================
// common/types.cpp
// Implementation of NodeId methods
// ============================================================

#include "common/types.hpp"

#include <iomanip>
#include <sstream>
#include <stdexcept>

// libsodium for random_bytes used in NodeId::random()
#include <sodium.h>

namespace p2p {

std::string NodeId::to_hex() const {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (auto b : data) {
        oss << std::setw(2) << static_cast<int>(b);
    }
    return oss.str();
}

NodeId NodeId::from_hex(std::string_view hex) {
    if (hex.size() != SIZE * 2) {
        throw std::invalid_argument("NodeId::from_hex: hex string must be 40 chars");
    }
    NodeId id;
    for (std::size_t i = 0; i < SIZE; ++i) {
        char hi = hex[i * 2];
        char lo = hex[i * 2 + 1];
        auto hex_val = [](char c) -> uint8_t {
            if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
            if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
            if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
            throw std::invalid_argument("NodeId::from_hex: invalid hex char");
        };
        id.data[i] = static_cast<uint8_t>((hex_val(hi) << 4) | hex_val(lo));
    }
    return id;
}

NodeId NodeId::random() {
    NodeId id;
    randombytes_buf(id.data.data(), id.data.size());
    return id;
}

NodeId NodeId::from_bytes(ByteSpan b) {
    if (b.size() != SIZE) {
        throw std::invalid_argument("NodeId::from_bytes: span must be 20 bytes");
    }
    NodeId id;
    std::copy(b.begin(), b.end(), id.data.begin());
    return id;
}

Bytes NodeId::to_bytes() const {
    return Bytes(data.begin(), data.end());
}

} // namespace p2p
