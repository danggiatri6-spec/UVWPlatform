#include "uvw/runtime/avatar/AvatarInstance.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace uvw::runtime::avatar {

namespace {

bool recomputeClothingTangents(
    const uvw::asset::MeshData& mesh,
    const std::vector<glm::vec3>& positions,
    const std::vector<glm::vec3>& normals,
    std::vector<glm::vec3>& tangentDeltas,
    std::vector<float>& tangentHandedness) {
    const std::size_t vertexCount = mesh.vertexCount();
    if (mesh.tangents.size() != vertexCount || mesh.texCoords0.size() != vertexCount ||
        positions.size() != vertexCount || normals.size() != vertexCount) return false;

    std::vector<glm::vec3> tangentSum(vertexCount, glm::vec3{0.0f});
    std::vector<glm::vec3> bitangentSum(vertexCount, glm::vec3{0.0f});
    std::vector<std::uint8_t> contributed(vertexCount, 0u);

    for (std::size_t index = 0; index + 2 < mesh.indices.size(); index += 3) {
        const std::uint32_t i0 = mesh.indices[index];
        const std::uint32_t i1 = mesh.indices[index + 1];
        const std::uint32_t i2 = mesh.indices[index + 2];
        if (i0 >= vertexCount || i1 >= vertexCount || i2 >= vertexCount) return false;

        const glm::vec3 e1 = positions[i1] - positions[i0];
        const glm::vec3 e2 = positions[i2] - positions[i0];
        const glm::vec2 d1 = mesh.texCoords0[i1] - mesh.texCoords0[i0];
        const glm::vec2 d2 = mesh.texCoords0[i2] - mesh.texCoords0[i0];
        const float determinant = d1.x * d2.y - d1.y * d2.x;
        if (!std::isfinite(determinant) || std::abs(determinant) <= 1.0e-10f) continue;

        const float inverse = 1.0f / determinant;
        const glm::vec3 tangent = (e1 * d2.y - e2 * d1.y) * inverse;
        const glm::vec3 bitangent = (e2 * d1.x - e1 * d2.x) * inverse;
        if (!std::isfinite(glm::dot(tangent, tangent)) ||
            !std::isfinite(glm::dot(bitangent, bitangent))) continue;

        for (const std::uint32_t vertex : {i0, i1, i2}) {
            tangentSum[vertex] += tangent;
            bitangentSum[vertex] += bitangent;
            contributed[vertex] = 1u;
        }
    }

    tangentDeltas.resize(vertexCount, glm::vec3{0.0f});
    tangentHandedness.resize(vertexCount, 1.0f);
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex) {
        const glm::vec3 sourceTangent(mesh.tangents[vertex]);
        const glm::vec3 n = glm::normalize(normals[vertex]);
        glm::vec3 tangent = contributed[vertex] ? tangentSum[vertex] : sourceTangent;
        tangent -= n * glm::dot(n, tangent);
        const float tangentLength2 = glm::dot(tangent, tangent);
        if (!std::isfinite(tangentLength2) || tangentLength2 <= 1.0e-12f) {
            tangent = sourceTangent - n * glm::dot(n, sourceTangent);
        }
        const float fallbackLength2 = glm::dot(tangent, tangent);
        if (!std::isfinite(fallbackLength2) || fallbackLength2 <= 1.0e-12f) return false;
        tangent *= glm::inversesqrt(fallbackLength2);

        float handedness = mesh.tangents[vertex].w;
        if (contributed[vertex]) {
            const float orientation = glm::dot(glm::cross(n, tangent), bitangentSum[vertex]);
            if (std::isfinite(orientation) && std::abs(orientation) > 1.0e-8f) {
                handedness = orientation < 0.0f ? -1.0f : 1.0f;
            }
        }
        tangentHandedness[vertex] = handedness;
        tangentDeltas[vertex] = tangent - sourceTangent;
    }
    return true;
}

} // namespace

AvatarInstance::AvatarInstance(AvatarInstance&& other) noexcept
    : _id(std::exchange(other._id, kInvalidAvatarInstanceId)),
      _state(std::exchange(other._state, InstanceLifecycleState::Uninitialized)),
      _asset(std::move(other._asset)),
      _capabilities(std::exchange(other._capabilities, AvatarRuntimeCapabilities{})),
      _poseState(std::move(other._poseState)),
      _morphState(std::move(other._morphState)),
      _appearanceState(std::move(other._appearanceState)),
      _morphDeltaCache(std::move(other._morphDeltaCache)) {}

AvatarInstance& AvatarInstance::operator=(AvatarInstance&& other) noexcept {
    if (this != &other) {
        _id = std::exchange(other._id, kInvalidAvatarInstanceId);
        _state = std::exchange(other._state, InstanceLifecycleState::Uninitialized);
        _asset = std::move(other._asset);
        _capabilities = std::exchange(other._capabilities, AvatarRuntimeCapabilities{});
        _poseState = std::move(other._poseState);
        _morphState = std::move(other._morphState);
        _appearanceState = std::move(other._appearanceState);
        _morphDeltaCache = std::move(other._morphDeltaCache);
    }
    return *this;
}

AvatarInstance AvatarInstance::create(
    std::shared_ptr<const uvw::asset::AvatarAsset> asset,
    std::string* errorOut,
    AvatarInstanceId explicitId) {
    AvatarInstance inst;
    inst._id = (explicitId != kInvalidAvatarInstanceId) ? explicitId : nextAvatarInstanceId();

    if (!asset) {
        inst._state = InstanceLifecycleState::Invalid;
        if (errorOut) {
            *errorOut = "AvatarAsset pointer is null.";
        }
        return inst;
    }

    const auto val = uvw::asset::AvatarAssetValidator::validate(*asset);
    if (!val.valid) {
        inst._state = InstanceLifecycleState::Invalid;
        if (errorOut && !val.errors.empty()) {
            *errorOut = val.errors.front();
        }
        return inst;
    }

    const bool staticExternalWithoutSkeleton =
        (asset->origin == uvw::asset::AvatarOrigin::ImportedExternal) &&
        asset->deformSkeleton.isEmpty() &&
        asset->skinning.empty();

    if (staticExternalWithoutSkeleton) {
        inst._poseState.clear();
    } else if (!inst._poseState.initialize(asset)) {
        inst._state = InstanceLifecycleState::Invalid;
        if (errorOut) {
            *errorOut = "Failed to initialize RuntimePoseState from AvatarAsset BindPose.";
        }
        return inst;
    }

    inst._asset = std::move(asset);
    inst._capabilities = AvatarRuntimeCapabilities::compute(*inst._asset);
    inst._morphState.initialize(*inst._asset);
    inst._appearanceState.initialize(*inst._asset);
    inst._state = InstanceLifecycleState::Ready;
    return inst;
}

AvatarSaveData AvatarInstance::exportSaveData() const {
    AvatarSaveData out;
    if (!_asset || !isReady()) {
        return out;
    }
    out.avatarUuid = _asset->identity.avatarUuid;
    out.origin = _asset->origin;
    out.assetVersion = _asset->identity.assetVersion;
    out.morphParamVersion = _asset->identity.morphParamVersion;

    if (_capabilities.avatar.bodyMorphSliders ||
        _capabilities.avatar.faceMorphSliders ||
        _capabilities.avatar.muscleMorphSliders ||
        _capabilities.avatar.genericMorphControls) {
        for (const auto& mt : _asset->morphTargets) {
            if (auto w = _morphState.morphWeight(mt.morphId)) {
                out.morphWeights[mt.morphId] = *w;
            }
        }
    }
    if (_capabilities.avatar.expressionControls) {
        for (const auto& expr : _asset->expressions) {
            if (auto w = _morphState.expressionWeight(expr.expressionId)) {
                out.expressionWeights[expr.expressionId] = *w;
            }
        }
    }
    return out;
}

bool AvatarInstance::applySaveData(const AvatarSaveData& saveData, std::string* errorOut) {
    if (!isReady() || !_asset) {
        if (errorOut) *errorOut = "AvatarInstance is not ready.";
        return false;
    }
    if (saveData.origin != _asset->origin) {
        if (errorOut) *errorOut = "AvatarSaveData origin mismatch.";
        return false;
    }
    if (saveData.assetVersion != _asset->identity.assetVersion ||
        saveData.morphParamVersion != _asset->identity.morphParamVersion) {
        if (errorOut) *errorOut = "AvatarSaveData version mismatch.";
        return false;
    }
    if (_capabilities.avatar.bodyMorphSliders ||
        _capabilities.avatar.faceMorphSliders ||
        _capabilities.avatar.muscleMorphSliders ||
        _capabilities.avatar.genericMorphControls) {
        for (const auto& [morphId, weight] : saveData.morphWeights) {
            _morphState.setMorphWeight(morphId, weight);
        }
    }
    if (_capabilities.avatar.expressionControls) {
        for (const auto& [exprId, weight] : saveData.expressionWeights) {
            _morphState.setExpressionWeight(exprId, weight);
        }
    }
    return true;
}

bool AvatarInstance::evaluateMorphDeltas(std::size_t meshIndex, MeshMorphDeltaBuffer& outDeltas) const {
    if (!isReady() || !_asset || meshIndex >= _asset->meshes.size()) {
        return false;
    }

    const std::uint64_t revision = _morphState.revision();
    const auto cached = _morphDeltaCache.find(meshIndex);
    if (cached != _morphDeltaCache.end() && cached->second.stateRevision == revision) {
        outDeltas = cached->second.deltas;
        return true;
    }

    MeshMorphDeltaBuffer evaluated;
    if (!RuntimeMorphEvaluator::evaluateMeshDeltas(
            *_asset, _morphState, _capabilities.avatar, meshIndex, evaluated)) {
        return false;
    }

    // Do not publish a cache entry if the state changed during evaluation.
    if (_morphState.revision() == revision) {
        _morphDeltaCache[meshIndex] = CachedMorphDeltas{revision, evaluated};
    }
    outDeltas = std::move(evaluated);
    return true;
}

bool AvatarInstance::evaluateDeformedMesh(
    std::size_t meshIndex,
    DeformedMeshBuffers& outBuffers) const {
    if (!isReady() || !_asset) return false;
    MeshMorphDeltaBuffer morphDeltas;
    if (!evaluateMorphDeltas(meshIndex, morphDeltas)) return false;
    const std::span<const glm::mat4> skinMatrices = _poseState.isInitialized()
        ? std::span<const glm::mat4>(_poseState.poseBuffer().skinMatrices())
        : std::span<const glm::mat4>{};
    return RuntimeMeshDeformer::evaluate(*_asset, meshIndex, skinMatrices, morphDeltas, outBuffers);
}

bool AvatarInstance::evaluateClothingPositions(
    std::string_view itemId,
    std::size_t fitIndex,
    std::vector<glm::vec3>& outPositions) const {
    if (!isReady() || !_asset) {
        return false;
    }
    for (const auto& entry : _asset->appearance.entries) {
        if (entry.itemId == itemId) {
            if (fitIndex >= entry.clothingFits.size()) {
                return false;
            }
            const auto& fit = entry.clothingFits[fitIndex];
            MeshMorphDeltaBuffer bodyDeltas;
            if (!evaluateMorphDeltas(fit.bodyMeshIndex, bodyDeltas)) {
                return false;
            }
            return ClothingFitEvaluator::evaluateClothingMesh(*_asset, fit, &bodyDeltas, outPositions);
        }
    }
    return false;
}

bool AvatarInstance::evaluateClothingDeformedMesh(
    std::string_view itemId,
    std::size_t fitIndex,
    DeformedMeshBuffers& outBuffers) const {
    if (!isReady() || !_asset) return false;

    const uvw::asset::ClothingFitBinding* fit = nullptr;
    for (const auto& entry : _asset->appearance.entries) {
        if (entry.itemId != itemId) continue;
        if (fitIndex >= entry.clothingFits.size()) return false;
        fit = &entry.clothingFits[fitIndex];
        break;
    }
    if (!fit || fit->clothingMeshIndex >= _asset->meshes.size()) return false;

    const auto& clothingMesh = _asset->meshes[fit->clothingMeshIndex];
    std::vector<glm::vec3> fittedPositions;
    if (!evaluateClothingPositions(itemId, fitIndex, fittedPositions) ||
        fittedPositions.size() != clothingMesh.vertexCount()) return false;

    MeshMorphDeltaBuffer clothingDeltas;
    if (!RuntimeMorphEvaluator::evaluateMeshDeltas(
            *_asset, _morphState, _capabilities.avatar, fit->clothingMeshIndex, clothingDeltas)) return false;

    std::vector<glm::vec3> finalPositions(clothingMesh.vertexCount());
    for (std::size_t vertex = 0; vertex < clothingMesh.vertexCount(); ++vertex) {
        finalPositions[vertex] = fittedPositions[vertex] + clothingDeltas.positionDeltas[vertex];
        clothingDeltas.positionDeltas[vertex] = finalPositions[vertex] - clothingMesh.positions[vertex];
    }

    // Recompute garment normals from the refitted geometry before applying the garment skin weights.
    if (!clothingMesh.normals.empty()) {
        std::vector<glm::vec3> accumulatedNormals(clothingMesh.vertexCount(), glm::vec3{0.0f});
        for (std::size_t index = 0; index + 2 < clothingMesh.indices.size(); index += 3) {
            const std::uint32_t i0 = clothingMesh.indices[index];
            const std::uint32_t i1 = clothingMesh.indices[index + 1];
            const std::uint32_t i2 = clothingMesh.indices[index + 2];
            if (i0 >= finalPositions.size() || i1 >= finalPositions.size() || i2 >= finalPositions.size()) return false;
            const glm::vec3 faceNormal = glm::cross(
                finalPositions[i1] - finalPositions[i0],
                finalPositions[i2] - finalPositions[i0]);
            if (glm::dot(faceNormal, faceNormal) <= 1e-16f) continue;
            accumulatedNormals[i0] += faceNormal;
            accumulatedNormals[i1] += faceNormal;
            accumulatedNormals[i2] += faceNormal;
        }
        for (std::size_t vertex = 0; vertex < clothingMesh.vertexCount(); ++vertex) {
            const float lengthSquared = glm::dot(accumulatedNormals[vertex], accumulatedNormals[vertex]);
            const glm::vec3 targetNormal = lengthSquared > 1e-16f
                ? accumulatedNormals[vertex] / std::sqrt(lengthSquared)
                : clothingMesh.normals[vertex];
            const glm::vec3 currentMorphedNormal =
                clothingMesh.normals[vertex] + clothingDeltas.normalDeltas[vertex];
            clothingDeltas.normalDeltas[vertex] += targetNormal - currentMorphedNormal;
        }
    }

    // Rebuild tangent directions from the refitted positions and UV0. UV0 is the
    // garment tangent basis; other UV channels remain available for material sampling.
    if (!clothingMesh.tangents.empty() && !clothingMesh.texCoords0.empty() &&
        !clothingMesh.normals.empty()) {
        std::vector<glm::vec3> finalNormals = clothingMesh.normals;
        if (finalNormals.size() != clothingMesh.vertexCount()) return false;
        for (std::size_t vertex = 0; vertex < finalNormals.size(); ++vertex) {
            if (!clothingDeltas.normalDeltas.empty()) {
                finalNormals[vertex] += clothingDeltas.normalDeltas[vertex];
            }
        }
        if (!recomputeClothingTangents(
                clothingMesh, finalPositions, finalNormals,
                clothingDeltas.tangentDeltas, clothingDeltas.tangentHandedness)) return false;
    }

    const std::span<const glm::mat4> skinMatrices = _poseState.isInitialized()
        ? std::span<const glm::mat4>(_poseState.poseBuffer().skinMatrices())
        : std::span<const glm::mat4>{};
    return RuntimeMeshDeformer::evaluate(
        *_asset, fit->clothingMeshIndex, skinMatrices, clothingDeltas, outBuffers);
}

void AvatarInstance::destroy() noexcept {
    _poseState.clear();
    _morphState.clear();
    _appearanceState.clear();
    _morphDeltaCache.clear();
    _capabilities = AvatarRuntimeCapabilities{};
    _asset.reset();
    _state = InstanceLifecycleState::Destroyed;
}

} // namespace uvw::runtime::avatar
