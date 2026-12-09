#include "uvw/runtime/avatar/RuntimeMeshDeformer.hpp"

#include <cmath>

#include <glm/gtc/matrix_inverse.hpp>

namespace uvw::runtime::avatar {

namespace {

bool validDeltaCount(std::size_t size, std::size_t vertexCount) noexcept {
    return size == 0 || size == vertexCount;
}

bool isFiniteVec3(const glm::vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool isFiniteVec4(const glm::vec4& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
        std::isfinite(value.z) && std::isfinite(value.w);
}

glm::vec3 normalizedOr(const glm::vec3& value, const glm::vec3& fallback) noexcept {
    const float lengthSquared = glm::dot(value, value);
    if (!std::isfinite(lengthSquared) || lengthSquared <= 1.0e-12f) {
        return fallback;
    }
    return value * glm::inversesqrt(lengthSquared);
}

} // namespace

bool RuntimeMeshDeformer::evaluate(
    const uvw::asset::AvatarAsset& asset,
    std::size_t meshIndex,
    std::span<const glm::mat4> skinMatrices,
    const MeshMorphDeltaBuffer& morphDeltas,
    DeformedMeshBuffers& outBuffers) {
    if (meshIndex >= asset.meshes.size()) return false;

    const auto& mesh = asset.meshes[meshIndex];
    const std::size_t vertexCount = mesh.vertexCount();
    if (vertexCount == 0 ||
        !validDeltaCount(morphDeltas.positionDeltas.size(), vertexCount) ||
        !validDeltaCount(morphDeltas.normalDeltas.size(), vertexCount) ||
        !validDeltaCount(morphDeltas.tangentDeltas.size(), vertexCount) ||
        !validDeltaCount(morphDeltas.tangentHandedness.size(), vertexCount)) {
        return false;
    }

    const uvw::asset::SkinningData* skin = nullptr;
    for (const auto& candidate : asset.skinning) {
        if (candidate.meshIndex == meshIndex) {
            if (skin) return false; // Ambiguous duplicate skin bindings are not supported.
            skin = &candidate;
        }
    }
    if (skin && skinMatrices.empty()) return false;

    // Build all streams off to the side; failures must not publish a partial mesh.
    DeformedMeshBuffers evaluated;
    evaluated.positions.resize(vertexCount);
    if (!mesh.normals.empty()) evaluated.normals.resize(vertexCount);
    if (!mesh.tangents.empty()) evaluated.tangents.resize(vertexCount);

    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        glm::vec3 position = mesh.positions[vertex];
        if (!morphDeltas.positionDeltas.empty()) position += morphDeltas.positionDeltas[vertex];

        glm::vec3 normal{0.0f};
        if (!mesh.normals.empty()) {
            normal = mesh.normals[vertex];
            if (!morphDeltas.normalDeltas.empty()) normal += morphDeltas.normalDeltas[vertex];
        }

        glm::vec4 tangent{0.0f};
        if (!mesh.tangents.empty()) {
            tangent = mesh.tangents[vertex];
            if (!morphDeltas.tangentDeltas.empty()) {
                tangent.x += morphDeltas.tangentDeltas[vertex].x;
                tangent.y += morphDeltas.tangentDeltas[vertex].y;
                tangent.z += morphDeltas.tangentDeltas[vertex].z;
            }
            if (!morphDeltas.tangentHandedness.empty()) {
                tangent.w = morphDeltas.tangentHandedness[vertex];
            }
        }

        // Reject non-finite morph results before they enter the deformation pipeline.
        if (!isFiniteVec3(position) ||
            (!mesh.normals.empty() && !isFiniteVec3(normal)) ||
            (!mesh.tangents.empty() && !isFiniteVec4(tangent))) return false;

        if (!skin) {
            evaluated.positions[vertex] = position;
            if (!mesh.normals.empty()) evaluated.normals[vertex] = normalizedOr(normal, mesh.normals[vertex]);
            if (!mesh.tangents.empty()) {
                const glm::vec3 direction = normalizedOr(glm::vec3(tangent), glm::vec3(mesh.tangents[vertex]));
                evaluated.tangents[vertex] = glm::vec4(direction, tangent.w);
            }
            if (!isFiniteVec3(evaluated.positions[vertex]) ||
                (!mesh.normals.empty() && !isFiniteVec3(evaluated.normals[vertex])) ||
                (!mesh.tangents.empty() && !isFiniteVec4(evaluated.tangents[vertex]))) return false;
            continue;
        }

        const auto influences = skin->vertexInfluences(vertex);
        if (influences.empty()) return false;

        glm::vec3 skinnedPosition{0.0f};
        glm::vec3 skinnedNormal{0.0f};
        glm::vec3 skinnedTangent{0.0f};
        float handedness = 0.0f;
        float weightSum = 0.0f;

        for (const auto& influence : influences) {
            if (influence.jointIndex < 0 ||
                static_cast<std::size_t>(influence.jointIndex) >= skinMatrices.size() ||
                !std::isfinite(influence.weight) ||
                (!skin->allowSignedWeights && (influence.weight < 0.0f || influence.weight > 1.0f))) {
                return false;
            }
            if (std::abs(influence.weight) <= 1.0e-8f) continue;

            const glm::mat4& matrix = skinMatrices[static_cast<std::size_t>(influence.jointIndex)];
            const glm::mat3 linear(matrix);
            const float determinant = glm::determinant(linear);
            const glm::mat3 normalMatrix = std::isfinite(determinant) && std::abs(determinant) > 1.0e-8f
                ? glm::transpose(glm::inverse(linear))
                : linear;

            skinnedPosition += influence.weight * glm::vec3(matrix * glm::vec4(position, 1.0f));
            if (!mesh.normals.empty()) skinnedNormal += influence.weight * (normalMatrix * normal);
            if (!mesh.tangents.empty()) {
                skinnedTangent += influence.weight * (linear * glm::vec3(tangent));
                handedness += influence.weight * tangent.w * (determinant < 0.0f ? -1.0f : 1.0f);
            }
            weightSum += influence.weight;
        }

        if (!std::isfinite(weightSum) || std::abs(weightSum) <= 1.0e-8f) return false;
        const float inverseWeight = 1.0f / weightSum;
        evaluated.positions[vertex] = skinnedPosition * inverseWeight;
        if (!mesh.normals.empty()) {
            evaluated.normals[vertex] = normalizedOr(skinnedNormal, normalizedOr(normal, mesh.normals[vertex]));
        }
        if (!mesh.tangents.empty()) {
            glm::vec3 direction = skinnedTangent * inverseWeight;
            if (!mesh.normals.empty()) {
                const glm::vec3 n = evaluated.normals[vertex];
                direction -= n * glm::dot(n, direction);
            }
            direction = normalizedOr(direction, glm::vec3(mesh.tangents[vertex]));
            const float w = std::abs(handedness) > 1.0e-6f ? (handedness < 0.0f ? -1.0f : 1.0f) : tangent.w;
            evaluated.tangents[vertex] = glm::vec4(direction, w);
        }
        if (!isFiniteVec3(evaluated.positions[vertex]) ||
            (!mesh.normals.empty() && !isFiniteVec3(evaluated.normals[vertex])) ||
            (!mesh.tangents.empty() && !isFiniteVec4(evaluated.tangents[vertex]))) return false;
    }

    outBuffers.positions.swap(evaluated.positions);
    outBuffers.normals.swap(evaluated.normals);
    outBuffers.tangents.swap(evaluated.tangents);
    return true;
}

} // namespace uvw::runtime::avatar
