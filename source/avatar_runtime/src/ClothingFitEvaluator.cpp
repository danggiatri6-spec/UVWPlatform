#include "uvw/runtime/avatar/ClothingFitEvaluator.hpp"

#include <cmath>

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
    if (!fit.targetTopologyId.empty() &&
        (fit.targetTopologyId != asset.nativeManifest.topologyStandard ||
         fit.targetVertexCount != bodyMesh.vertexCount() ||
         fit.targetIndexCount != bodyMesh.indices.size() ||
         fit.targetTopologyFingerprint == 0 ||
         fit.targetTopologyFingerprint != bodyMesh.topologyFingerprint())) return false;
    if (fit.vertexFits.size() != clothVCount) {
        return false;
    }

    if (bodyDeltas && bodyDeltas->positionDeltas.size() != bodyVCount) {
        return false;
    }

    outPositions.resize(clothVCount);
    for (std::size_t v = 0; v < clothVCount; ++v) {
        const auto& vf = fit.vertexFits[v];
        glm::vec3 trianglePositions[3];
        glm::vec3 fitted{0.0f, 0.0f, 0.0f};
        float weightSum = 0.0f;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t bIdx = vf.bodyVertexIndices[k];
            if (bIdx >= bodyVCount || !std::isfinite(vf.weights[k]) || vf.weights[k] < -1e-4f) return false;
            glm::vec3 bPos = bodyMesh.positions[bIdx];
            if (bodyDeltas) bPos += bodyDeltas->positionDeltas[bIdx];
            trianglePositions[k] = bPos;
            fitted += vf.weights[k] * bPos;
            weightSum += vf.weights[k];
        }
        if (!std::isfinite(weightSum) || std::abs(weightSum - 1.0f) > 1e-3f ||
            !std::isfinite(vf.normalOffsetDistance)) return false;
        if (std::abs(vf.normalOffsetDistance) > 1e-8f) {
            glm::vec3 normal = glm::cross(trianglePositions[1] - trianglePositions[0],
                                          trianglePositions[2] - trianglePositions[0]);
            const float normalLength = glm::length(normal);
            if (normalLength <= 1e-8f) return false;
            normal /= normalLength;
            outPositions[v] = fitted + normal * vf.normalOffsetDistance + vf.normalOffset;
        } else {
            outPositions[v] = fitted + vf.normalOffset;
        }
    }

    return true;
}

} // namespace uvw::runtime::avatar
