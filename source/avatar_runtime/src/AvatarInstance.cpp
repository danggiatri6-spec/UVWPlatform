#include "uvw/runtime/avatar/AvatarInstance.hpp"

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

void AvatarInstance::destroy() noexcept {
    _poseState.clear();
    _morphState.clear();
    _appearanceState.clear();
    _capabilities = AvatarRuntimeCapabilities{};
    _asset.reset();
    _state = InstanceLifecycleState::Destroyed;
}

} // namespace uvw::runtime::avatar
