#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/BindPose.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/avatar/SkeletonDefinition.hpp>
#include <uvw/runtime/avatar/AnimationGraphPlayer.hpp>
#include <uvw/runtime/avatar/AnimationPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>
#include <uvw/runtime/avatar/RuntimePoseState.hpp>

namespace uvw::overte {

struct OverteJointDescriptor {
    std::string name;
    std::int32_t parentIndex = -1;
};

struct OverteJointStateUpdate {
    int overteJointIndex = -1;
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 translation{0.0f, 0.0f, 0.0f};
    float priority = 1.0f;
};

class IOverteJointStateSink {
public:
    virtual ~IOverteJointStateSink() = default;

    [[nodiscard]] virtual bool isLoaded() const noexcept = 0;
    [[nodiscard]] virtual bool isRenderable() const noexcept = 0;
    [[nodiscard]] virtual bool isOwningThread() const noexcept = 0;
    [[nodiscard]] virtual std::size_t modelJointCount() const noexcept = 0;

    // Pinned Overte Rig::setJointState currently ignores both valid and priority.
    // Use clearJointState() to release an override; priority is not arbitration.
    // This bridge therefore assumes exclusive ownership of the joints it updates.
    virtual void setJointState(
        int index,
        bool valid,
        const glm::quat& rotation,
        const glm::vec3& translation,
        float priority) = 0;
    virtual void clearJointState(int index) = 0;
};

struct OverteJointMappingEntry {
    uvw::avatar::JointIndex sourceIndex = uvw::avatar::kInvalidJointIndex;
    int targetIndex = -1;
    uvw::avatar::BoneID boneId = uvw::avatar::kInvalidBoneID;
    glm::quat bindRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 bindTranslation{0.0f, 0.0f, 0.0f};
    glm::vec3 bindScale{1.0f, 1.0f, 1.0f};
};

struct OverteSkeletonMapping {
    std::size_t sourceJointCount = 0;
    std::size_t targetJointCount = 0;
    std::size_t mappedJointCount = 0;
    std::size_t missingTargetJointCount = 0;
    std::vector<OverteJointMappingEntry> entries;
    std::vector<std::string> warnings;
    std::vector<uvw::avatar::BoneID> expectedBoneOrder;
    std::vector<std::string> expectedJointNames;

    [[nodiscard]] bool isValid() const noexcept {
        return sourceJointCount > 0 && mappedJointCount > 0 && entries.size() == sourceJointCount;
    }
};

struct OverteMappingOptions {
    bool allowMissingTargetJoints = false;
    bool requireMatchingParentTopology = true;
};

/// Builds an explicit joint mapping from UVW SkeletonDefinition + BindPose to Overte HFM joints.
/// Supports reordered target joints and optionally missing target joints without per-frame lookups.
[[nodiscard]] bool buildOverteSkeletonMapping(
    const uvw::avatar::SkeletonDefinition& sourceSkeleton,
    const uvw::avatar::BindPose* sourceBindPose,
    const uvw::avatar::CanonicalRigBinding* sourceRigBinding,
    const std::vector<OverteJointDescriptor>& targetJoints,
    const OverteMappingOptions& options,
    OverteSkeletonMapping& outMapping,
    std::string* errorOut = nullptr);

/// Thread-checked, zero-allocation-per-frame pose bridge from UVW RuntimePoseState to Overte Joint State.
class OvertePoseBridge final {
public:
    OvertePoseBridge() = default;

    [[nodiscard]] bool initialize(
        OverteSkeletonMapping mapping,
        std::uint64_t modelInstanceId = 1,
        std::string* errorOut = nullptr);

    void markDestroyed() noexcept;
    void reset() noexcept;

    [[nodiscard]] bool isInitialized() const noexcept { return _initialized && !_destroyed; }
    [[nodiscard]] bool isDestroyed() const noexcept { return _destroyed; }
    [[nodiscard]] std::uint64_t modelInstanceId() const noexcept { return _modelInstanceId; }
    [[nodiscard]] const OverteSkeletonMapping& mapping() const noexcept { return _mapping; }
    [[nodiscard]] bool hasActivePose() const noexcept { return _hasActivePose; }

    [[nodiscard]] bool applyPose(
        const uvw::runtime::avatar::RuntimePoseState& pose,
        IOverteJointStateSink& sink,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    [[nodiscard]] bool resetToBindPose(
        IOverteJointStateSink& sink,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    /// Evaluates or holds AnimationGraphPlayer state and forwards resulting poses to Overte.
    [[nodiscard]] bool stepGraphAnimation(
        uvw::runtime::avatar::AnimationGraphPlayer& player,
        float deltaSeconds,
        uvw::runtime::avatar::AvatarInstance& avatar,
        IOverteJointStateSink& sink,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    /// Stops AnimationGraphPlayer, resets AvatarInstance pose to BindPose, and updates Overte to BindPose.
    [[nodiscard]] bool stopGraphAnimation(
        uvw::runtime::avatar::AnimationGraphPlayer& player,
        uvw::runtime::avatar::AvatarInstance& avatar,
        IOverteJointStateSink& sink,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    /// Evaluates or holds AnimationPlayer state and forwards resulting poses to Overte.
    [[nodiscard]] bool stepClipAnimation(
        uvw::runtime::avatar::AnimationPlayer& player,
        float deltaSeconds,
        uvw::runtime::avatar::AvatarInstance& avatar,
        IOverteJointStateSink& sink,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    /// Stops AnimationPlayer, resets AvatarInstance pose to BindPose, and updates Overte to BindPose.
    [[nodiscard]] bool stopClipAnimation(
        uvw::runtime::avatar::AnimationPlayer& player,
        uvw::runtime::avatar::AvatarInstance& avatar,
        IOverteJointStateSink& sink,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

private:
    [[nodiscard]] bool validateSinkAndPriority(
        const IOverteJointStateSink& sink,
        float priority,
        std::string* errorOut) const;

    OverteSkeletonMapping _mapping;
    std::vector<OverteJointStateUpdate> _scratchUpdates;
    std::uint64_t _modelInstanceId = 0;
    bool _initialized = false;
    bool _destroyed = false;
    bool _hasActivePose = false;
};

} // namespace uvw::overte
