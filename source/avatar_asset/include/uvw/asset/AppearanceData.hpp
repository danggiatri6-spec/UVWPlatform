#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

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
    std::string targetTopologyId; // UVW native topology standard, when applicable
    std::string targetSourceTopologyId; // imported source mesh family (e.g. MPFB2 basemesh)
    std::string targetSourceTopologyVersion;
    std::uint32_t targetVertexCount = 0;
    std::uint32_t targetIndexCount = 0;
    std::uint64_t targetTopologyFingerprint = 0;
};

/// Axis-specific MHCLO offset scale reference in UVW's MakeHuman Y-up mesh basis.
struct ClothingAxisScaleReference {
    std::uint32_t bodyVertexIndices[2] = {0, 0};
    float referenceDistance = 0.0f;
    std::uint8_t coordinateAxis = 0;
};

/// Per-vertex barycentric surface-fitting reference to a base body mesh (MakeHuman .mhclo style).
struct ClothingVertexFit {
    std::uint32_t bodyVertexIndices[3] = {0, 0, 0};
    float weights[3] = {1.0f, 0.0f, 0.0f};
    // Legacy fixed world-space offset.
    glm::vec3 normalOffset{0.0f, 0.0f, 0.0f};
    // Optional UVW-authored offset along the current deformed surface normal.
    float normalOffsetDistance = 0.0f;
    // Optional local surface-frame offset for authored fits; MHCLO source offsets are retained separately in object space.
    glm::vec3 surfaceFrameOffset{0.0f, 0.0f, 0.0f};
    bool hasSurfaceFrameOffset = false;
    // Original MHCLO offset in the imported MakeHuman Y-up object-space basis.
    glm::vec3 mhcloSourceOffset{0.0f};
    bool hasMhcloSourceOffset = false;
};

struct ClothingFitBinding {
    std::uint32_t clothingMeshIndex = 0;
    std::uint32_t bodyMeshIndex = 0;
    std::vector<ClothingVertexFit> vertexFits;
    std::string targetTopologyId; // UVW native topology standard, when applicable
    std::string targetSourceTopologyId; // imported source mesh family (e.g. MPFB2 basemesh)
    std::string targetSourceTopologyVersion;
    std::uint32_t targetVertexCount = 0;
    std::uint32_t targetIndexCount = 0;
    std::uint64_t targetTopologyFingerprint = 0;
    std::array<ClothingAxisScaleReference, 3> mhcloScaleReferences{};
    bool hasMhcloScaleReferences = false;
};

struct AppearanceEntry {
    std::string itemId;
    AppearanceSlot slot = AppearanceSlot::Clothing;
    bool visible = true;
    std::vector<std::uint32_t> meshIndices;
    std::vector<MaterialOverride> materialOverrides;
    std::vector<HiddenFaceGroup> hiddenFaceGroups;
    std::vector<ClothingFitBinding> clothingFits;
    AssetExtensions extensions;
};

/// Avatar appearance configuration (separate from MeshData and SkeletonDefinition).
struct AppearanceData {
    std::vector<AppearanceEntry> entries;
    AssetExtensions extensions;
};

} // namespace uvw::asset
