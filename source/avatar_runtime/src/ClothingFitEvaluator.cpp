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
    const bool nativeTopologyMismatch = !fit.targetTopologyId.empty() && fit.targetTopologyId != asset.nativeManifest.topologyStandard;
    const bool sourceTopologyMismatch = !fit.targetSourceTopologyId.empty() &&
        (fit.targetSourceTopologyId != bodyMesh.sourceTopologyId ||
         fit.targetSourceTopologyVersion.empty() ||
         fit.targetSourceTopologyVersion != bodyMesh.sourceTopologyVersion);
    if (nativeTopologyMismatch || sourceTopologyMismatch ||
        ((!fit.targetTopologyId.empty() || !fit.targetSourceTopologyId.empty()) &&
         (fit.targetVertexCount != bodyMesh.vertexCount() || fit.targetIndexCount != bodyMesh.indices.size() ||
          fit.targetTopologyFingerprint == 0 || fit.targetTopologyFingerprint != bodyMesh.topologyFingerprint()))) return false;
    if (fit.vertexFits.size() != clothVCount) {
        return false;
    }

    if (bodyDeltas && bodyDeltas->positionDeltas.size() != bodyVCount) {
        return false;
    }

    glm::vec3 axisScale{1.0f};
    if (fit.hasMhcloScaleReferences) {
        std::uint8_t seenScaleAxes = 0u;
        for (const auto& reference : fit.mhcloScaleReferences) {
            if (reference.coordinateAxis > 2u ||
                reference.bodyVertexIndices[0] >= bodyVCount ||
                reference.bodyVertexIndices[1] >= bodyVCount ||
                reference.bodyVertexIndices[0] == reference.bodyVertexIndices[1] ||
                !std::isfinite(reference.referenceDistance) ||
                reference.referenceDistance <= 1.0e-8f) return false;
            const std::uint8_t axisBit = static_cast<std::uint8_t>(1u << reference.coordinateAxis);
            if ((seenScaleAxes & axisBit) != 0u) return false;
            seenScaleAxes |= axisBit;
            glm::vec3 p0 = bodyMesh.positions[reference.bodyVertexIndices[0]];
            glm::vec3 p1 = bodyMesh.positions[reference.bodyVertexIndices[1]];
            if (bodyDeltas) { p0 += bodyDeltas->positionDeltas[reference.bodyVertexIndices[0]]; p1 += bodyDeltas->positionDeltas[reference.bodyVertexIndices[1]]; }
            const float currentDistance = std::abs(p1[reference.coordinateAxis] - p0[reference.coordinateAxis]);
            const float factor = currentDistance / reference.referenceDistance;
            if (!std::isfinite(factor) || factor < 0.0f) return false;
            axisScale[reference.coordinateAxis] = factor;
        }
        if (seenScaleAxes != 0x07u) return false;
    }

    // Keep caller-visible output unchanged unless every clothing vertex evaluates successfully.
    std::vector<glm::vec3> evaluatedPositions(clothVCount);
    for (std::size_t v = 0; v < clothVCount; ++v) {
        const auto& vf = fit.vertexFits[v];
        glm::vec3 trianglePositions[3];
        glm::vec3 fitted{0.0f, 0.0f, 0.0f};
        float weightSum = 0.0f;
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t bIdx = vf.bodyVertexIndices[k];
            if (bIdx >= bodyVCount || !std::isfinite(vf.weights[k])) return false;
            glm::vec3 bPos = bodyMesh.positions[bIdx];
            if (bodyDeltas) bPos += bodyDeltas->positionDeltas[bIdx];
            trianglePositions[k] = bPos;
            fitted += vf.weights[k] * bPos;
            weightSum += vf.weights[k];
        }
        if (!std::isfinite(weightSum) || std::abs(weightSum - 1.0f) > 1e-3f ||
            !std::isfinite(vf.normalOffsetDistance) ||
            !std::isfinite(vf.surfaceFrameOffset.x) ||
            !std::isfinite(vf.surfaceFrameOffset.y) ||
            !std::isfinite(vf.surfaceFrameOffset.z) ||
            !std::isfinite(vf.mhcloSourceOffset.x) ||
            !std::isfinite(vf.mhcloSourceOffset.y) ||
            !std::isfinite(vf.mhcloSourceOffset.z)) return false;

        glm::vec3 dynamicOffset{0.0f};
        const glm::vec3 baseEdge = bodyMesh.positions[vf.bodyVertexIndices[1]] -
                                   bodyMesh.positions[vf.bodyVertexIndices[0]];
        const glm::vec3 baseCross = glm::cross(
            baseEdge,
            bodyMesh.positions[vf.bodyVertexIndices[2]] - bodyMesh.positions[vf.bodyVertexIndices[0]]);
        const float baseEdgeLength = glm::length(baseEdge);
        const float baseNormalLength = glm::length(baseCross);
        if (vf.hasMhcloSourceOffset) {
            // MPFB2 adds the MHCLO offset directly in object space. Axis references
            // refine its per-component scale when present; otherwise factors stay 1.
            dynamicOffset += vf.mhcloSourceOffset * axisScale;
        } else if (vf.hasSurfaceFrameOffset) {
            if (baseEdgeLength <= 1e-8f || baseNormalLength <= 1e-8f) return false;
            const glm::vec3 deformedEdge = trianglePositions[1] - trianglePositions[0];
            const glm::vec3 deformedCross = glm::cross(
                deformedEdge, trianglePositions[2] - trianglePositions[0]);
            const float tangentLength = glm::length(deformedEdge);
            const float normalLength = glm::length(deformedCross);
            if (tangentLength <= 1e-8f || normalLength <= 1e-8f) return false;
            const glm::vec3 tangent = deformedEdge / tangentLength;
            const glm::vec3 normal = deformedCross / normalLength;
            const glm::vec3 bitangent = glm::cross(normal, tangent);
            dynamicOffset += tangent * vf.surfaceFrameOffset.x +
                             bitangent * vf.surfaceFrameOffset.y +
                             normal * vf.surfaceFrameOffset.z;
        }
        if (std::abs(vf.normalOffsetDistance) > 1e-8f) {
            glm::vec3 normal = glm::cross(trianglePositions[1] - trianglePositions[0],
                                          trianglePositions[2] - trianglePositions[0]);
            const float normalLength = glm::length(normal);
            if (normalLength <= 1e-8f) return false;
            dynamicOffset += (normal / normalLength) * vf.normalOffsetDistance;
        }
        const glm::vec3 position = fitted + dynamicOffset + vf.normalOffset;
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) {
            return false;
        }
        evaluatedPositions[v] = position;
    }

    outPositions.swap(evaluatedPositions);
    return true;
}

} // namespace uvw::runtime::avatar
