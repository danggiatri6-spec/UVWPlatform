#pragma once

#include <vector>

#include <glm/glm.hpp>

#include "BindPose.hpp"
#include "JointDefinition.hpp"
#include "MathTypes.hpp"
#include "SkeletonDefinition.hpp"

namespace uvw::avatar {

/// Runtime joint pose storage with Forward Kinematics (FK) and skinning matrix evaluation.
class PoseBuffer {
public:
    void resize(std::size_t jointCount);
    void resetToBindPose(const BindPose& bindPose);

    [[nodiscard]] std::size_t jointCount() const noexcept { return _localTransforms.size(); }

    void setLocalTransform(JointIndex idx, const Transform& transform);
    [[nodiscard]] const Transform& localTransform(JointIndex idx) const { return _localTransforms.at(static_cast<std::size_t>(idx)); }

    [[nodiscard]] const std::vector<glm::mat4>& modelMatrices() const noexcept { return _modelMatrices; }
    [[nodiscard]] const glm::mat4& modelMatrix(JointIndex idx) const { return _modelMatrices.at(static_cast<std::size_t>(idx)); }

    [[nodiscard]] const std::vector<glm::mat4>& skinMatrices() const noexcept { return _skinMatrices; }
    [[nodiscard]] const glm::mat4& skinMatrix(JointIndex idx) const { return _skinMatrices.at(static_cast<std::size_t>(idx)); }

    /// Evaluates Model Space matrices in parent-before-child topological order.
    bool evaluateFK(const SkeletonDefinition& skeleton);

    /// Recursively computes a single joint's absolute Model Space transform from local poses
    /// (adapted from Overte AnimSkeleton::getAbsolutePose, Apache-2.0).
    [[nodiscard]] Transform evaluateAbsolutePose(const SkeletonDefinition& skeleton, JointIndex idx) const;

    /// Computes M_skin[i] = M_current_model[i] * IBM[i].
    bool computeSkinMatrices(const BindPose& bindPose);

private:
    std::vector<Transform> _localTransforms;
    std::vector<glm::mat4> _modelMatrices;
    std::vector<glm::mat4> _skinMatrices;
};

} // namespace uvw::avatar
