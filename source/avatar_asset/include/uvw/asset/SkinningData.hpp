#pragma once

#include <cstdint>
#include <span>

#include <glm/glm.hpp>
#include <vector>

#include <uvw/avatar/JointDefinition.hpp>

#include "AssetTypes.hpp"

namespace uvw::asset {

struct SkinInfluence {
    uvw::avatar::JointIndex jointIndex = uvw::avatar::kInvalidJointIndex;
    float weight = 0.0f;
};

/**
 * High-precision Linear Blend Skinning (LBS) asset data with variable influences per vertex (CSR).
 * - Uses Actual Deform Skeleton JointIndex (never Canonical BoneID).
 * - Does NOT hardcode max 4 influences per vertex.
 * - Runtime CPU/GPU compression (e.g. 4-bone uint8/uint16 packing) is separate and deferred.
 */
struct SkinningData {
    std::uint32_t meshIndex = 0;
    ResourceId resourceId;
    /// CSR offsets of size (vertexCount + 1): vertex v uses influences[offsets[v] .. offsets[v+1]).
    std::vector<std::uint32_t> vertexInfluenceOffsets;
    std::vector<SkinInfluence> influences;
    /// True only for affine source interpolation (e.g. MHCLO extrapolation) that can yield negative LBS weights.
    bool allowSignedWeights = false;
    /// Skin-specific inverse bind matrices in UVW JointIndex order; empty means use skeleton bind pose.
    std::vector<glm::mat4> inverseBindMatrices;
    AssetExtensions extensions;

    [[nodiscard]] std::size_t vertexCount() const noexcept {
        return vertexInfluenceOffsets.empty() ? 0 : (vertexInfluenceOffsets.size() - 1);
    }

    [[nodiscard]] std::span<const SkinInfluence> vertexInfluences(std::size_t vertexIdx) const noexcept {
        if (vertexIdx + 1 >= vertexInfluenceOffsets.size()) {
            return {};
        }
        const std::uint32_t begin = vertexInfluenceOffsets[vertexIdx];
        const std::uint32_t end = vertexInfluenceOffsets[vertexIdx + 1];
        if (begin > end || end > influences.size()) {
            return {};
        }
        return std::span<const SkinInfluence>(influences.data() + begin, end - begin);
    }

    /// Helper to append influences for one vertex in CSR order.
    void addVertexInfluences(std::span<const SkinInfluence> vertexInfs);
};

} // namespace uvw::asset
