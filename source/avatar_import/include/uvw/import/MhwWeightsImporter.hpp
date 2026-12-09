#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <uvw/asset/SkinningData.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/avatar/SkeletonDefinition.hpp>
namespace uvw::import {
struct MhwImportStats { std::size_t appliedGroups = 0; std::size_t ignoredGroups = 0; std::size_t assignedVertices = 0; };
/// Applies MPFB2 MHW per-bone replacement groups to an interpolated UVW garment skin.
class MhwWeightsImporter {
public:
    [[nodiscard]] static bool applyOverrides(
        std::string_view mhwJson, std::size_t meshVertexCount,
        const uvw::avatar::SkeletonDefinition& skeleton,
        const uvw::avatar::CanonicalRigBinding& canonicalRig,
        uvw::asset::SkinningData& inOutSkinning,
        MhwImportStats* statsOut = nullptr, std::string* errorOut = nullptr,
        std::span<const std::uint32_t> sourceVertexIndices = {},
        std::size_t sourceVertexCount = 0);
    /// Normalize final per-vertex algebraic sums after all ordered MHW sidecar layers.
    [[nodiscard]] static bool normalizeFinalWeights(
        std::size_t meshVertexCount, uvw::asset::SkinningData& inOutSkinning,
        std::string* errorOut = nullptr);
};
} // namespace uvw::import
