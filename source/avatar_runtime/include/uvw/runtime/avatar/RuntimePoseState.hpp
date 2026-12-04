#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/avatar/JointDefinition.hpp>
#include <uvw/avatar/MathTypes.hpp>
#include <uvw/avatar/PoseBuffer.hpp>

namespace uvw::runtime::avatar {

/// Per-instance mutable pose state reusing uvw::avatar::PoseBuffer, SkeletonDefinition, and BindPose.
class RuntimePoseState {
public:
    bool initialize(std::shared_ptr<const uvw::asset::AvatarAsset> asset);
    void clear() noexcept;

    [[nodiscard]] bool isInitialized() const noexcept { return _asset != nullptr; }
    [[nodiscard]] std::size_t jointCount() const noexcept { return _poseBuffer.jointCount(); }
    [[nodiscard]] uvw::avatar::JointIndex findJoint(uvw::avatar::BoneID boneId) const noexcept;

    bool resetToBindPose();
    bool setLocalTransform(uvw::avatar::JointIndex idx, const uvw::avatar::Transform& transform);
    [[nodiscard]] const uvw::avatar::Transform& localTransform(uvw::avatar::JointIndex idx) const;

    bool evaluateModelPose();
    bool computeSkinMatrices();

    /// Applies a complete local pose and updates FK/skinning matrices transactionally.
    bool applyLocalPose(const std::vector<uvw::avatar::Transform>& localTransforms);

    [[nodiscard]] const uvw::avatar::PoseBuffer& poseBuffer() const noexcept { return _poseBuffer; }

private:
    std::shared_ptr<const uvw::asset::AvatarAsset> _asset;
    uvw::avatar::PoseBuffer _poseBuffer;
};

} // namespace uvw::runtime::avatar
