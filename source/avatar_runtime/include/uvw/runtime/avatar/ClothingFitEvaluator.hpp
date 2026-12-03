#pragma once

#include <vector>

#include <glm/glm.hpp>

#include <uvw/asset/AvatarAsset.hpp>

#include "RuntimeMorphEvaluator.hpp"

namespace uvw::runtime::avatar {

/// Evaluates fitted clothing vertex positions from deformed body mesh vertices
/// using barycentric surface-fitting weights + normalOffset.
class ClothingFitEvaluator {
public:
    [[nodiscard]] static bool evaluateClothingMesh(
        const uvw::asset::AvatarAsset& asset,
        const uvw::asset::ClothingFitBinding& fit,
        const MeshMorphDeltaBuffer* bodyDeltas,
        std::vector<glm::vec3>& outPositions);
};

} // namespace uvw::runtime::avatar
