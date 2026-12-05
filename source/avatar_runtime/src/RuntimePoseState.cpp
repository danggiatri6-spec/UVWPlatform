#include "uvw/runtime/avatar/RuntimePoseState.hpp"

namespace uvw::runtime::avatar {

bool RuntimePoseState::initialize(std::shared_ptr<const uvw::asset::AvatarAsset> asset) {
    clear();
    if (!asset || !asset->bindPose.isValid()) {
        return false;
    }
    _asset = std::move(asset);
    _poseBuffer.resetToBindPose(_asset->bindPose);
    return _poseBuffer.computeSkinMatrices(_asset->bindPose);
}

void RuntimePoseState::clear() noexcept {
    _asset.reset();
    _poseBuffer.resize(0);
}

uvw::avatar::JointIndex RuntimePoseState::findJoint(uvw::avatar::BoneID boneId) const noexcept {
    if (!_asset) {
        return uvw::avatar::kInvalidJointIndex;
    }
    return _asset->canonicalRig.findJoint(boneId);
}

bool RuntimePoseState::resetToBindPose() {
    if (!_asset || !_asset->bindPose.isValid()) {
        return false;
    }
    _poseBuffer.resetToBindPose(_asset->bindPose);
    return _poseBuffer.computeSkinMatrices(_asset->bindPose);
}

bool RuntimePoseState::setLocalTransform(uvw::avatar::JointIndex idx, const uvw::avatar::Transform& transform) {
    if (!_asset || idx < 0 || static_cast<std::size_t>(idx) >= _poseBuffer.jointCount()) {
        return false;
    }
    _poseBuffer.setLocalTransform(idx, transform);
    return true;
}

const uvw::avatar::Transform& RuntimePoseState::localTransform(uvw::avatar::JointIndex idx) const {
    return _poseBuffer.localTransform(idx);
}

bool RuntimePoseState::evaluateModelPose() {
    if (!_asset) {
        return false;
    }
    return _poseBuffer.evaluateFK(_asset->deformSkeleton);
}

bool RuntimePoseState::computeSkinMatrices() {
    if (!_asset) {
        return false;
    }
    return _poseBuffer.computeSkinMatrices(_asset->bindPose);
}

bool RuntimePoseState::applyLocalPose(
    const std::vector<uvw::avatar::Transform>& localTransforms) {
    if (!_asset || !_asset->bindPose.isValid() ||
        localTransforms.size() != _poseBuffer.jointCount()) {
        return false;
    }

    std::vector<uvw::avatar::Transform> previous;
    previous.reserve(_poseBuffer.jointCount());
    for (std::size_t i = 0; i < _poseBuffer.jointCount(); ++i) {
        previous.push_back(_poseBuffer.localTransform(static_cast<uvw::avatar::JointIndex>(i)));
    }

    const auto restore = [&]() {
        for (std::size_t i = 0; i < previous.size(); ++i) {
            _poseBuffer.setLocalTransform(static_cast<uvw::avatar::JointIndex>(i), previous[i]);
        }
        (void)evaluateModelPose();
        (void)computeSkinMatrices();
    };

    for (std::size_t i = 0; i < localTransforms.size(); ++i) {
        const auto joint = static_cast<uvw::avatar::JointIndex>(i);
        if (!localTransforms[i].isFinite() || !localTransforms[i].hasValidScale() ||
            !localTransforms[i].isValidRotation()) {
            restore();
            return false;
        }
        _poseBuffer.setLocalTransform(joint, localTransforms[i]);
    }

    if (!evaluateModelPose() || !computeSkinMatrices()) {
        restore();
        return false;
    }
    return true;
}

} // namespace uvw::runtime::avatar
