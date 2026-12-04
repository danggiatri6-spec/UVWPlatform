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

bool RuntimePoseState::matchesSkeleton(const uvw::avatar::SkeletonDefinition& skeleton) const noexcept {
    if (!_asset || _asset->deformSkeleton.jointCount() != skeleton.jointCount()) {
        return false;
    }
    const auto& runtimeJoints = _asset->deformSkeleton.joints();
    const auto& expectedJoints = skeleton.joints();
    for (std::size_t i = 0; i < runtimeJoints.size(); ++i) {
        if (runtimeJoints[i].name != expectedJoints[i].name ||
            runtimeJoints[i].parentIndex != expectedJoints[i].parentIndex) {
            return false;
        }
    }
    return true;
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

} // namespace uvw::runtime::avatar
