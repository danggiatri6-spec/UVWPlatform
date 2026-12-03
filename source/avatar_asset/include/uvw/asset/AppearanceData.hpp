#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "AssetTypes.hpp"

namespace uvw::asset {

enum class AppearanceSlot : std::uint8_t {
    Skin = 0,
    Hair,
    Eyes,
    Eyebrows,
    Makeup,
    Clothing,
    Accessories,
};

struct MaterialOverride {
    std::uint32_t targetMaterialIndex = 0;
    std::uint32_t overrideMaterialIndex = 0;
};

/// Defines body mesh triangles/submeshes hidden underneath clothing to prevent skin poke-through.
struct HiddenFaceGroup {
    std::uint32_t targetMeshIndex = 0;
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    std::string maskTag;
};

struct AppearanceEntry {
    std::string itemId;
    AppearanceSlot slot = AppearanceSlot::Clothing;
    bool visible = true;
    std::vector<std::uint32_t> meshIndices;
    std::vector<MaterialOverride> materialOverrides;
    std::vector<HiddenFaceGroup> hiddenFaceGroups;
    AssetExtensions extensions;
};

/// Avatar appearance configuration (separate from MeshData and SkeletonDefinition).
struct AppearanceData {
    std::vector<AppearanceEntry> entries;
    AssetExtensions extensions;
};

} // namespace uvw::asset
