#pragma once

#include <span>
#include <vector>

#include <glm/glm.hpp>

#include "JointDefinition.hpp"
#include "MathTypes.hpp"
#include "SkeletonDefinition.hpp"

namespace uvw::avatar {

/// Stores reference Local Bind Transforms, precomputed Model Bind Matrices, and Inverse Bind Matrices.
class BindPose {
public:
    /// Builds BindPose from a validated SkeletonDefinition.
    /// Returns false if skeleton fails validation or has a singular bind matrix.
    [[nodiscard]] bool buildFromSkeleton(const SkeletonDefinition& skeleton);
    /// Replaces computed inverse bind matrices with a validated skin-provided set.
    [[nodiscard]] bool overrideInverseBindMatrices(std::span<const glm::mat4> matrices);

    [[nodiscard]] bool isValid() const noexcept { return _valid; }
    [[nodiscard]] std::size_t jointCount() const noexcept { return _localTransforms.size(); }

    [[nodiscard]] const std::vector<Transform>& localTransforms() const noexcept { return _localTransforms; }
    [[nodiscard]] const std::vector<glm::mat4>& modelMatrices() const noexcept { return _modelMatrices; }
    [[nodiscard]] const std::vector<glm::mat4>& inverseBindMatrices() const noexcept { return _inverseBindMatrices; }

    [[nodiscard]] const Transform& localTransform(JointIndex idx) const { return _localTransforms.at(static_cast<std::size_t>(idx)); }
    [[nodiscard]] const glm::mat4& modelMatrix(JointIndex idx) const { return _modelMatrices.at(static_cast<std::size_t>(idx)); }
    [[nodiscard]] const glm::mat4& inverseBindMatrix(JointIndex idx) const { return _inverseBindMatrices.at(static_cast<std::size_t>(idx)); }

private:
    bool _valid = false;
    std::vector<Transform> _localTransforms;
    std::vector<glm::mat4> _modelMatrices;
    std::vector<glm::mat4> _inverseBindMatrices;
};

} // namespace uvw::avatar
