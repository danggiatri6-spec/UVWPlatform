#include "uvw/render/AvatarRenderBridge.hpp"

#include <utility>

namespace uvw::render {

AvatarRenderBridge::AvatarRenderBridge(IAvatarRenderBackend& backend) noexcept
    : _backend(backend) {}

AvatarRenderBridge::~AvatarRenderBridge() {
    detachAll();
}

BridgeResult AvatarRenderBridge::attach(
    const uvw::runtime::avatar::AvatarInstance& instance,
    std::string* errorOut) {
    if (!instance.isReady() || !instance.asset()) {
        if (errorOut) *errorOut = "Cannot attach an AvatarInstance that is not ready.";
        return BridgeResult::InvalidInstance;
    }

    if (_handles.contains(instance.id())) {
        if (errorOut) *errorOut = "AvatarInstance is already attached to this renderer.";
        return BridgeResult::AlreadyAttached;
    }

    const auto& sourceCapabilities = instance.avatarCapabilities();
    const RenderAvatarCapabilities capabilities{
        sourceCapabilities.bodyMorphSliders,
        sourceCapabilities.faceMorphSliders,
        sourceCapabilities.muscleMorphSliders,
        sourceCapabilities.nativeSkeleton,
        sourceCapabilities.animationRetargeting,
        sourceCapabilities.expressionControls
    };

    RenderAvatarHandle handle = kInvalidRenderAvatarHandle;
    std::string backendError;
    if (!_backend.createAvatar(*instance.asset(), capabilities, handle, backendError) ||
        handle == kInvalidRenderAvatarHandle) {
        if (errorOut) {
            *errorOut = backendError.empty()
                ? "Renderer backend failed to create an Avatar resource."
                : std::move(backendError);
        }
        if (handle != kInvalidRenderAvatarHandle) {
            _backend.destroyAvatar(handle);
        }
        return BridgeResult::BackendFailure;
    }

    _handles.emplace(instance.id(), handle);
    return BridgeResult::Success;
}

BridgeResult AvatarRenderBridge::synchronize(
    uvw::runtime::avatar::AvatarInstance& instance,
    std::string* errorOut) {
    if (!instance.isReady()) {
        if (errorOut) *errorOut = "Cannot synchronize an AvatarInstance that is not ready.";
        return BridgeResult::InvalidInstance;
    }

    const auto found = _handles.find(instance.id());
    if (found == _handles.end()) {
        if (errorOut) *errorOut = "AvatarInstance has not been attached to this renderer.";
        return BridgeResult::NotAttached;
    }

    std::span<const glm::mat4> skinMatrices;
    auto& poseState = instance.poseState();
    if (poseState.isInitialized()) {
        if (!poseState.evaluateModelPose() || !poseState.computeSkinMatrices()) {
            if (errorOut) *errorOut = "Avatar Runtime failed to evaluate the current skinning pose.";
            return BridgeResult::PoseEvaluationFailure;
        }
        skinMatrices = poseState.poseBuffer().skinMatrices();
    }

    std::string backendError;
    if (!_backend.updatePose(found->second, skinMatrices, backendError)) {
        if (errorOut) *errorOut = backendError.empty() ? "Renderer backend rejected the pose update." : backendError;
        return BridgeResult::BackendFailure;
    }

    if (!buildMorphWeights(instance, _morphScratch) ||
        !buildExpressionWeights(instance, _expressionScratch)) {
        if (errorOut) *errorOut = "Failed to build the Avatar morph/expression update.";
        return BridgeResult::InvalidInstance;
    }

    if (!_backend.updateMorphWeights(found->second, _morphScratch, backendError)) {
        if (errorOut) *errorOut = backendError.empty()
            ? "Renderer backend rejected the morph-weight update."
            : backendError;
        return BridgeResult::BackendFailure;
    }

    if (!_backend.updateExpressionWeights(found->second, _expressionScratch, backendError)) {
        if (errorOut) *errorOut = backendError.empty()
            ? "Renderer backend rejected the expression-weight update."
            : backendError;
        return BridgeResult::BackendFailure;
    }

    return BridgeResult::Success;
}

BridgeResult AvatarRenderBridge::detach(
    uvw::runtime::avatar::AvatarInstanceId instanceId) noexcept {
    const auto found = _handles.find(instanceId);
    if (found == _handles.end()) {
        return BridgeResult::NotAttached;
    }
    _backend.destroyAvatar(found->second);
    _handles.erase(found);
    return BridgeResult::Success;
}

void AvatarRenderBridge::detachAll() noexcept {
    for (const auto& [instanceId, handle] : _handles) {
        (void)instanceId;
        _backend.destroyAvatar(handle);
    }
    _handles.clear();
    _morphScratch.clear();
    _expressionScratch.clear();
}

bool AvatarRenderBridge::isAttached(
    uvw::runtime::avatar::AvatarInstanceId instanceId) const noexcept {
    return _handles.contains(instanceId);
}

bool AvatarRenderBridge::buildMorphWeights(
    const uvw::runtime::avatar::AvatarInstance& instance,
    std::vector<RenderMorphWeight>& outWeights) const {
    outWeights.clear();
    const auto& entries = instance.morphState().morphEntries();
    outWeights.reserve(entries.size());
    for (const auto& entry : entries) {
        if (entry.morphId.empty()) {
            return false;
        }
        outWeights.push_back(RenderMorphWeight{entry.morphId, entry.meshIndex, entry.weight});
    }
    return true;
}

bool AvatarRenderBridge::buildExpressionWeights(
    const uvw::runtime::avatar::AvatarInstance& instance,
    std::vector<RenderExpressionWeight>& outWeights) const {
    outWeights.clear();
    const auto asset = instance.asset();
    if (!asset) {
        return false;
    }
    outWeights.reserve(asset->expressions.size());
    for (const auto& expression : asset->expressions) {
        if (expression.expressionId.empty()) {
            return false;
        }
        outWeights.push_back(RenderExpressionWeight{
            expression.expressionId,
            instance.morphState().expressionWeight(expression.expressionId).value_or(0.0f)});
    }
    return true;
}

} // namespace uvw::render
