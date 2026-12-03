#include "uvw/runtime/avatar/ClothingFitEvaluator.hpp"

namespace uvw::runtime::avatar {

bool ClothingFitEvaluator::evaluateClothingMesh(
    const uvw::asset::AvatarAsset& asset,
    const uvw::asset::ClothingFitBinding& fit,
    const MeshMorphDeltaBuffer* bodyDeltas,
    std::vector<glm::vec3>& outPositions) {
    if (fit.clothingMeshIndex >= asset.meshes.size() ||
        fit.bodyMeshIndex >= asset.meshes.size() ||
        fit.clothingMeshIndex == fit.bodyMeshIndex) {
        return false;
    }

    const auto& bodyMesh = asset.meshes[fit.bodyMeshIndex];
    const auto& clothMesh = asset.meshes[fit.clothingMeshIndex];
    const std::size_t bodyVCount = bodyMesh.vertexCount();
    const std::size_t clothVCount = clothMesh.vertexCount();
    if (fit.vertexFits.size() != clothVCount) {
        return false;
    }

    if (bodyDeltas && bodyDeltas->positionDeltas.size() != bodyVCount) {
        return false;
    }

    outPositions.resize(clothVCount);
    for (std::size_t v = 0; v < clothVCount; ++v) {
        const auto& vf = fit.vertexFits[v];
        glm::vec3 fitted{0.0f, 0.0f, 0.0f};
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t bIdx = vf.bodyVertexIndices[k];
            if (bIdx >= bodyVCount) {
                return false;
            }
            glm::vec3 bPos = bodyMesh.positions[bIdx];
            if (bodyDeltas) {
                bPos += bodyDeltas->positionDeltas[bIdx];
            }
            fitted += vf.weights[k] * bPos;
        }
        outPositions[v] = fitted + vf.normalOffset;
    }

    return true;
}

} // namespace uvw::runtime::avatar
