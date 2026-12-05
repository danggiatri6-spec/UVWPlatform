/*
 * PoseBuffer::evaluateAbsolutePose is adapted from:
 * Overte (https://github.com/overte-org/overte)
 * File: libraries/animation/src/AnimSkeleton.cpp (AnimSkeleton::getAbsolutePose)
 * Commit: 306d7a9f1aeb2877fec531227adaaa9d0f828dd2
 * Original Copyright (c) 2015 High Fidelity, Inc. All rights reserved.
 * License: Apache License, Version 2.0
 * Modifications: Uses UVW SkeletonDefinition & Transform::compose without Qt/HFM.
 */
#include "uvw/avatar/PoseBuffer.hpp"

namespace uvw::avatar {

void PoseBuffer::resize(std::size_t jointCount) {
    _localTransforms.assign(jointCount, Transform{});
    _modelMatrices.assign(jointCount, glm::mat4(1.0f));
    _skinMatrices.assign(jointCount, glm::mat4(1.0f));
}

void PoseBuffer::resetToBindPose(const BindPose& bindPose) {
    _localTransforms = bindPose.localTransforms();
    _modelMatrices = bindPose.modelMatrices();
    _skinMatrices.assign(_localTransforms.size(), glm::mat4(1.0f));
}

void PoseBuffer::setLocalTransform(JointIndex idx, const Transform& transform) {
    _localTransforms.at(static_cast<std::size_t>(idx)) = transform;
}

bool PoseBuffer::evaluateFK(const SkeletonDefinition& skeleton) {
    const std::size_t n = skeleton.jointCount();
    if (n == 0 || _localTransforms.size() != n) {
        return false;
    }

    _modelMatrices.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        const JointIndex parent = skeleton.joints()[i].parentIndex;
        const glm::mat4 localMat = _localTransforms[i].toMatrix();
        if (parent == kInvalidJointIndex) {
            _modelMatrices[i] = localMat;
        } else {
            if (parent < 0 || static_cast<std::size_t>(parent) >= i) {
                return false;
            }
            _modelMatrices[i] = _modelMatrices[static_cast<std::size_t>(parent)] * localMat;
        }
    }
    return true;
}

Transform PoseBuffer::evaluateAbsolutePose(const SkeletonDefinition& skeleton, JointIndex idx) const {
    if (idx < 0 || static_cast<std::size_t>(idx) >= _localTransforms.size() ||
        _localTransforms.size() != skeleton.jointCount()) {
        return Transform{};
    }
    const JointIndex parent = skeleton.joint(idx).parentIndex;
    if (parent == kInvalidJointIndex) {
        return _localTransforms[static_cast<std::size_t>(idx)];
    }
    return Transform::compose(evaluateAbsolutePose(skeleton, parent), _localTransforms[static_cast<std::size_t>(idx)]);
}

bool PoseBuffer::computeSkinMatrices(const BindPose& bindPose) {
    if (!bindPose.isValid() || bindPose.jointCount() != _modelMatrices.size()) {
        return false;
    }

    const std::size_t n = _modelMatrices.size();
    _skinMatrices.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        _skinMatrices[i] = _modelMatrices[i] * bindPose.inverseBindMatrices()[i];
    }
    return true;
}

} // namespace uvw::avatar
