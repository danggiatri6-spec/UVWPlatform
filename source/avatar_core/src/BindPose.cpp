#include "uvw/avatar/BindPose.hpp"

#include <cmath>

#include "uvw/avatar/SkeletonValidator.hpp"

namespace uvw::avatar {

bool BindPose::overrideInverseBindMatrices(std::span<const glm::mat4> matrices) {
    if (!_valid || matrices.size() != _inverseBindMatrices.size()) return false;
    for (const auto& matrix : matrices) {
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                if (!std::isfinite(matrix[col][row])) return false;
            }
        }
        const float det = glm::determinant(matrix);
        if (!std::isfinite(det) || std::abs(det) < 1e-8f) return false;
    }
    _inverseBindMatrices.assign(matrices.begin(), matrices.end());
    return true;
}

bool BindPose::buildFromSkeleton(const SkeletonDefinition& skeleton) {
    _valid = false;
    _localTransforms.clear();
    _modelMatrices.clear();
    _inverseBindMatrices.clear();

    const ValidationResult val = SkeletonValidator::validate(skeleton);
    if (!val.valid) {
        return false;
    }

    const std::size_t n = skeleton.jointCount();
    _localTransforms.resize(n);
    _modelMatrices.resize(n);
    _inverseBindMatrices.resize(n);

    for (std::size_t i = 0; i < n; ++i) {
        const JointDefinition& joint = skeleton.joints()[i];
        _localTransforms[i] = joint.localBindTransform;

        const glm::mat4 localMat = joint.localBindTransform.toMatrix();
        if (joint.parentIndex == kInvalidJointIndex) {
            _modelMatrices[i] = localMat;
        } else {
            _modelMatrices[i] = _modelMatrices[static_cast<std::size_t>(joint.parentIndex)] * localMat;
        }

        const float det = glm::determinant(_modelMatrices[i]);
        if (!std::isfinite(det) || std::abs(det) < 1e-8f) {
            _localTransforms.clear();
            _modelMatrices.clear();
            _inverseBindMatrices.clear();
            return false;
        }
        _inverseBindMatrices[i] = glm::inverse(_modelMatrices[i]);
    }

    _valid = true;
    return true;
}

} // namespace uvw::avatar
