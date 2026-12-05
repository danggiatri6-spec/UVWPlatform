#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <uvw/asset/AvatarAsset.hpp>

namespace uvw::import {

/// Converts an MHCLO mapping into UVW-native appearance/fit metadata.
/// The clothing mesh itself must already have been imported (normally from its companion OBJ/GLB).
class MhcloClothingImporter {
public:
    [[nodiscard]] static bool buildAppearanceEntry(
        std::string_view mhcloText,
        const uvw::asset::AvatarAsset& avatar,
        std::uint32_t clothingMeshIndex,
        std::uint32_t bodyMeshIndex,
        std::string itemId,
        uvw::asset::AppearanceEntry& outEntry,
        std::string* errorOut = nullptr,
        uvw::asset::SkinningData* outClothingSkinning = nullptr);
};

} // namespace uvw::import
