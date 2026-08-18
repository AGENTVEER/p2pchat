#pragma once

#include "p2p/common/types/Types.hpp"
#include "p2p/common/utilities/SecureMemory.hpp"
#include <array>
#include <vector>
#include <string>

namespace p2p::domain {

struct NodeIdentity {
    common::PeerId peerId{};
    common::PublicKey publicKey{};

    [[nodiscard]] constexpr bool operator==(const NodeIdentity& other) const noexcept = default;
};

class KeyPair {
public:
    NodeIdentity identity{};
    std::array<uint8_t, 32> privateKey{};

    KeyPair() = default;
    
    KeyPair(const NodeIdentity& ident, std::span<const uint8_t, 32> priv)
        : identity(ident) {
        std::copy_n(priv.begin(), 32, privateKey.begin());
    }

    ~KeyPair() {
        common::SecureMemory::wipe(privateKey.data(), privateKey.size());
    }

    KeyPair(const KeyPair& other) = default;
    KeyPair& operator=(const KeyPair& other) = default;

    KeyPair(KeyPair&& other) noexcept 
        : identity(other.identity), privateKey(other.privateKey) {
        common::SecureMemory::wipe(other.privateKey.data(), other.privateKey.size());
    }

    KeyPair& operator=(KeyPair&& other) noexcept {
        if (this != &other) {
            identity = other.identity;
            privateKey = other.privateKey;
            common::SecureMemory::wipe(other.privateKey.data(), other.privateKey.size());
        }
        return *this;
    }
};

struct IdentityProfile {
    std::string alias;
};

} // namespace p2p::domain
