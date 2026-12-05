#include "uvw/runtime/avatar/AvatarInstance.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace uvw::runtime::avatar {

AvatarInstance::AvatarInstance(AvatarInstance&& other) noexcept
    : _id(std::exchange(other._id, kInvalidAvatarInstanceId)),
      _state(std::exchange(other._state, InstanceLifecycleState::Uninitialized)),
      _asset(std::move(other._asset)),
      _capabilities(std::exchange(other._capabilities, AvatarRuntimeCapabilities{})),
      _poseState(std::move(other._poseState)),
      _morphState(std::move(other._morphState)),
      _appearanceState(std::move(other._appearanceState)) {}

AvatarInstance& AvatarInstance::operator=(AvatarInstance&& other) noexcept {
    if (this != &other) {
        _id = std::exchange(other._id, kInvalidAvatarInstanceId);
        _state = std::exchange(other._state, InstanceLifecycleState::Uninitialized);
        _asset = std::move(other._asset);
        _capabilities = std::exchange(other._capabilities, AvatarRuntimeCapabilities{});
        _poseState = std::move(other._poseState);
        _morphState = std::move(other._morphState);
        _appearanceState = std::move(other._appearanceState);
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
    if (!isReady() || !_asset) {
        return false;
    }
    return RuntimeMorphEvaluator::evaluateMeshDeltas(
        *_asset, _morphState, _capabilities.avatar, meshIndex, outDeltas);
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
    _capabilities = AvatarRuntimeCapabilities{};
    _asset.reset();
    _state = InstanceLifecycleState::Destroyed;
}

} // namespace uvw::runtime::avatar
