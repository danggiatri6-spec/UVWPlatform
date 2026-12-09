#pragma once

#include <filesystem>
#include <string_view>
#include <vector>

namespace uvw::import {

/// Resolves MPFB2 garment weight sidecars in the same precedence order as ClothesService:
/// common weights, forced groups, then the first rig-specific file (including MPFB2 fallbacks).
class MhwSidecarResolver {
public:
    [[nodiscard]] static bool isValidRigType(std::string_view rigType) noexcept;

    [[nodiscard]] static std::vector<std::filesystem::path> resolveExisting(
        const std::filesystem::path& mhcloPath,
        std::string_view rigType);
};

} // namespace uvw::import
