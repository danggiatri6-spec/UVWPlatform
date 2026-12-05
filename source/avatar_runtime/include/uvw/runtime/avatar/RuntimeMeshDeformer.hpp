#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include <glm/glm.hpp>

#include <uvw/asset/AvatarAsset.hpp>

#include "RuntimeMorphEvaluator.hpp"

namespace uvw::runtime::avatar {

/// CPU-deformed vertex streams after morph accumulation and linear-blend skinning.
struct DeformedMeshBuffers {
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    std::vector<glm::vec4> tangents;
};

/// Reference CPU deformation path shared by tests, tools, and renderer fallbacks.
class RuntimeMeshDeformer {
public:
    [[nodiscard]] static bool evaluate(
        const uvw::asset::AvatarAsset& asset,
        std::size_t meshIndex,
        std::span<const glm::mat4> skinMatrices,
        const MeshMorphDeltaBuffer& morphDeltas,
        DeformedMeshBuffers& outBuffers);
};

} // namespace uvw::runtime::avatar
