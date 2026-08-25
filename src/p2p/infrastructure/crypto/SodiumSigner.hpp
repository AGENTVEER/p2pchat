#pragma once

// src/p2p/infrastructure/crypto/SodiumSigner.hpp

#include "p2p/domain/identity/ISigner.hpp"
#include "p2p/domain/identity/KeyPair.hpp"

#include <memory>

namespace p2p {

class SodiumSigner : public ISigner {
public:
    explicit SodiumSigner(const KeyPair& keyPair) noexcept;

    [[nodiscard]] std::vector<std::byte> sign(std::span<const std::byte> data) const override;
    [[nodiscard]] bool                   verify(
        std::span<const std::byte> data,
        std::span<const std::byte> signature,
        const PublicKey&           pubKey) const override;

    [[nodiscard]] static bool verifyStatic(
        std::span<const std::byte> data,
        std::span<const std::byte> signature,
        const PublicKey&           pubKey) noexcept;

private:
    std::array<std::byte, 64> privateKeyBytes_{};
};

}  // namespace p2p
