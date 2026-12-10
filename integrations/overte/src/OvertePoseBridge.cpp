#include <uvw/overte/OvertePoseBridge.hpp>

#include <cmath>
#include <unordered_map>
#include <utility>

#include <uvw/avatar/SkeletonValidator.hpp>

namespace uvw::overte {
namespace {

constexpr float kMinQuaternionLength = 1.0e-6f;
constexpr float kMinPositiveScale = 1.0e-6f;
constexpr float kScaleTolerance = 1.0e-4f;

void setError(std::string* errorOut, const std::string& message) {
    if (errorOut) {
        *errorOut = message;
    }
}

bool isFiniteVec3(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool isFiniteQuat(const glm::quat& q) noexcept {
    return std::isfinite(q.x) && std::isfinite(q.y) &&
           std::isfinite(q.z) && std::isfinite(q.w);
}

bool isValidScale(const glm::vec3& s) noexcept {
    return isFiniteVec3(s) &&
           s.x > kMinPositiveScale &&
           s.y > kMinPositiveScale &&
           s.z > kMinPositiveScale;
}

bool isValidRotation(const glm::quat& q) noexcept {
    if (!isFiniteQuat(q)) {
        return false;
    }
    const float len = glm::length(q);
    return std::isfinite(len) && len >= kMinQuaternionLength;
}

} // namespace

bool buildOverteSkeletonMapping(
    const uvw::avatar::SkeletonDefinition& sourceSkeleton,
    const uvw::avatar::BindPose* sourceBindPose,
    const uvw::avatar::CanonicalRigBinding* sourceRigBinding,
    const std::vector<OverteJointDescriptor>& targetJoints,
    const OverteMappingOptions& options,
    OverteSkeletonMapping& outMapping,
    std::string* errorOut) {

    outMapping = {};

    if (sourceSkeleton.isEmpty()) {
        setError(errorOut, "Source SkeletonDefinition is empty.");
        return false;
    }
    if (targetJoints.empty()) {
        setError(errorOut, "Target Overte HFM joint list is empty.");
        return false;
    }

    const auto validation = uvw::avatar::SkeletonValidator::validate(sourceSkeleton);
    if (!validation.valid) {
        std::string msg = "Source SkeletonDefinition is invalid:";
        for (const auto& err : validation.errors) {
            msg += " " + err + ";";
        }
        setError(errorOut, msg);
        return false;
    }

    uvw::avatar::BindPose rebuiltBindPose;
    const uvw::avatar::BindPose* activeBindPose = sourceBindPose;
    if (!activeBindPose || !activeBindPose->isValid() ||
        activeBindPose->jointCount() != sourceSkeleton.jointCount()) {
        if (!rebuiltBindPose.buildFromSkeleton(sourceSkeleton)) {
            setError(errorOut, "Unable to build a valid BindPose from source SkeletonDefinition.");
            return false;
        }
        activeBindPose = &rebuiltBindPose;
        outMapping.warnings.emplace_back(
            "Source BindPose was missing or stale; rebuilt local BindPose from SkeletonDefinition.");
    }

    std::unordered_map<std::string, int> targetIndexByName;
    targetIndexByName.reserve(targetJoints.size());
    for (std::size_t i = 0; i < targetJoints.size(); ++i) {
        if (targetJoints[i].name.empty()) {
            setError(errorOut, "Target Overte joint " + std::to_string(i) + " has an empty name.");
            return false;
        }
        auto [it, inserted] = targetIndexByName.emplace(targetJoints[i].name, static_cast<int>(i));
        if (!inserted) {
            setError(errorOut, "Target Overte skeleton contains duplicate joint name: " + targetJoints[i].name);
            return false;
        }
    }

    const std::size_t sourceCount = sourceSkeleton.jointCount();
    outMapping.sourceJointCount = sourceCount;
    outMapping.targetJointCount = targetJoints.size();
    outMapping.entries.reserve(sourceCount);
    outMapping.expectedBoneOrder.reserve(sourceCount);
    outMapping.expectedJointNames.reserve(sourceCount);

    std::vector<int> sourceToTarget(sourceCount, -1);
    for (std::size_t i = 0; i < sourceCount; ++i) {
        const auto& srcJoint = sourceSkeleton.joints()[i];
        const auto it = targetIndexByName.find(srcJoint.name);
        if (it == targetIndexByName.end()) {
            if (!options.allowMissingTargetJoints) {
                setError(errorOut, "Target Overte skeleton is missing joint '" + srcJoint.name + "'.");
                outMapping = {};
                return false;
            }
            ++outMapping.missingTargetJointCount;
            outMapping.warnings.push_back(
                "Target Overte skeleton is missing joint '" + srcJoint.name + "'; joint will be skipped.");
        } else {
            sourceToTarget[i] = it->second;
            ++outMapping.mappedJointCount;
        }
    }

    if (outMapping.mappedJointCount == 0) {
        setError(errorOut, "No joints in source SkeletonDefinition matched the target Overte skeleton.");
        outMapping = {};
        return false;
    }

    for (std::size_t i = 0; i < sourceCount; ++i) {
        const auto& srcJoint = sourceSkeleton.joints()[i];
        const int targetIdx = sourceToTarget[i];

        if (targetIdx >= 0 && options.requireMatchingParentTopology) {
            const int targetParentIdx = targetJoints[static_cast<std::size_t>(targetIdx)].parentIndex;
            if (srcJoint.parentIndex == uvw::avatar::kInvalidJointIndex) {
                if (targetParentIdx != -1) {
                    setError(
                        errorOut,
                        "Skeleton parent topology mismatch at root joint '" + srcJoint.name + "'.");
                    outMapping = {};
                    return false;
                }
            } else {
                const int expectedTargetParent = sourceToTarget[srcJoint.parentIndex];
                if (expectedTargetParent >= 0 && targetParentIdx != expectedTargetParent) {
                    setError(
                        errorOut,
                        "Skeleton parent topology mismatch at joint '" + srcJoint.name + "'.");
                    outMapping = {};
                    return false;
                }
            }
        }

        const auto& bindLocal = activeBindPose->localTransform(static_cast<uvw::avatar::JointIndex>(i));
        if (!isFiniteVec3(bindLocal.translation) ||
            !isValidRotation(bindLocal.rotation) ||
            !isValidScale(bindLocal.scale)) {
            setError(errorOut, "BindPose contains invalid transform at joint '" + srcJoint.name + "'.");
            outMapping = {};
            return false;
        }

        const auto srcIndex = static_cast<uvw::avatar::JointIndex>(i);
        const auto boneId = sourceRigBinding
            ? sourceRigBinding->findBone(srcIndex)
            : uvw::avatar::kInvalidBoneID;

        OverteJointMappingEntry entry;
        entry.sourceIndex = srcIndex;
        entry.targetIndex = targetIdx;
        entry.boneId = boneId;
        entry.bindRotation = glm::normalize(bindLocal.rotation);
        entry.bindTranslation = bindLocal.translation;
        entry.bindScale = bindLocal.scale;
        outMapping.entries.push_back(std::move(entry));
        outMapping.expectedBoneOrder.push_back(boneId);
        outMapping.expectedJointNames.push_back(srcJoint.name);
    }

    return true;
}

bool OvertePoseBridge::initialize(
    OverteSkeletonMapping mapping,
    std::uint64_t modelInstanceId,
    std::string* errorOut) {

    reset();
    if (!mapping.isValid()) {
        setError(errorOut, "Cannot initialize OvertePoseBridge with an invalid skeleton mapping.");
        return false;
    }

    _mapping = std::move(mapping);
    _modelInstanceId = modelInstanceId;
    _scratchUpdates.reserve(_mapping.mappedJointCount);
    _initialized = true;
    _destroyed = false;
    _hasActivePose = false;
    return true;
}

void OvertePoseBridge::markDestroyed() noexcept {
    _destroyed = true;
    _initialized = false;
    _hasActivePose = false;
    _scratchUpdates.clear();
}

void OvertePoseBridge::reset() noexcept {
    _mapping = {};
    _scratchUpdates.clear();
    _modelInstanceId = 0;
    _initialized = false;
    _destroyed = false;
    _hasActivePose = false;
}

bool OvertePoseBridge::validateSinkAndPriority(
    const IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) const {

    if (_destroyed) {
        setError(errorOut, "Cannot update pose after AvatarModelInstance has been destroyed.");
        return false;
    }
    if (!_initialized) {
        setError(errorOut, "OvertePoseBridge is not initialized.");
        return false;
    }
    if (!sink.isLoaded() || !sink.isRenderable()) {
        setError(errorOut, "Target Overte Model is not loaded and renderable.");
        return false;
    }
    if (!sink.isOwningThread()) {
        setError(errorOut, "Overte joint state updates must run on the Model owning thread.");
        return false;
    }
    if (!std::isfinite(priority) || priority < 0.0f) {
        setError(errorOut, "Pose priority must be finite and non-negative.");
        return false;
    }
    if (sink.modelJointCount() != _mapping.targetJointCount) {
        setError(errorOut, "Target Overte Model joint count no longer matches the initialized skeleton mapping.");
        return false;
    }
    return true;
}

bool OvertePoseBridge::applyPose(
    const uvw::runtime::avatar::RuntimePoseState& pose,
    IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) {

    if (!validateSinkAndPriority(sink, priority, errorOut)) {
        return false;
    }
    if (!pose.isInitialized()) {
        setError(errorOut, "RuntimePoseState is not initialized.");
        return false;
    }
    if (pose.jointCount() != _mapping.sourceJointCount) {
        setError(errorOut, "RuntimePoseState joint count does not match the initialized UVW skeleton.");
        return false;
    }

    // Verify canonical BoneID identity order when canonical bones are present, catching
    // same-count mismatched skeletons before touching Overte Rig state.
    for (std::size_t i = 0; i < _mapping.sourceJointCount; ++i) {
        const auto expectedBoneId = _mapping.expectedBoneOrder[i];
        if (expectedBoneId != uvw::avatar::kInvalidBoneID) {
            const auto foundIdx = pose.findJoint(expectedBoneId);
            if (foundIdx != static_cast<uvw::avatar::JointIndex>(i)) {
                setError(
                    errorOut,
                    "RuntimePoseState skeleton identity or BoneID order does not match the initialized Overte mapping.");
                return false;
            }
        }
    }

    _scratchUpdates.clear();
    for (std::size_t i = 0; i < _mapping.entries.size(); ++i) {
        const auto& entry = _mapping.entries[i];
        if (entry.targetIndex < 0) {
            continue;
        }

        const auto& transform = pose.poseBuffer().localTransform(entry.sourceIndex);
        if (!isFiniteVec3(transform.translation)) {
            setError(errorOut, "RuntimePoseState contains a non-finite joint translation.");
            return false;
        }
        if (!isValidRotation(transform.rotation)) {
            setError(errorOut, "RuntimePoseState contains a non-finite or zero-length joint rotation.");
            return false;
        }
        if (!isValidScale(transform.scale)) {
            setError(errorOut, "RuntimePoseState contains a non-finite or non-positive joint scale.");
            return false;
        }
        if (glm::length(transform.scale - entry.bindScale) > kScaleTolerance) {
            setError(errorOut, "Runtime joint scale changes are not supported by Overte Model::setJointState.");
            return false;
        }

        _scratchUpdates.push_back(OverteJointStateUpdate{
            entry.targetIndex,
            glm::normalize(transform.rotation),
            transform.translation,
            priority
        });
    }

    for (const auto& update : _scratchUpdates) {
        sink.setJointState(
            update.overteJointIndex,
            true,
            update.rotation,
            update.translation,
            update.priority);
    }

    _hasActivePose = true;
    return true;
}

bool OvertePoseBridge::resetToBindPose(
    IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) {

    if (!validateSinkAndPriority(sink, priority, errorOut)) {
        return false;
    }

    // Overte Rig::clearJointState() removes the override and restores the
    // AnimSkeleton default relative pose. Writing the bind transform through
    // setJointState() would leave an active override that masks later animation.
    for (const auto& entry : _mapping.entries) {
        if (entry.targetIndex < 0) {
            continue;
        }
        sink.clearJointState(entry.targetIndex);
    }

    _hasActivePose = false;
    return true;
}

bool OvertePoseBridge::stepGraphAnimation(
    uvw::runtime::avatar::AnimationGraphPlayer& player,
    float deltaSeconds,
    uvw::runtime::avatar::AvatarInstance& avatar,
    IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) {

    if (!validateSinkAndPriority(sink, priority, errorOut)) {
        return false;
    }
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) {
        setError(errorOut, "Animation deltaSeconds must be finite and non-negative.");
        return false;
    }
    if (!player.isConfigured()) {
        setError(errorOut, "AnimationGraphPlayer does not have a valid configured graph.");
        return false;
    }

    if (player.isPlaying()) {
        if (!player.update(deltaSeconds, avatar)) {
            setError(errorOut, "AnimationGraphPlayer failed to evaluate pose onto AvatarInstance.");
            return false;
        }
        return applyPose(avatar.poseState(), sink, priority, errorOut);
    }

    // Paused: preserve existing applied pose if already pushed; otherwise evaluate current paused time.
    if (_hasActivePose) {
        return true;
    }
    if (!player.evaluateCurrentPose(avatar)) {
        setError(errorOut, "AnimationGraphPlayer failed to evaluate paused pose onto AvatarInstance.");
        return false;
    }
    return applyPose(avatar.poseState(), sink, priority, errorOut);
}

bool OvertePoseBridge::stopGraphAnimation(
    uvw::runtime::avatar::AnimationGraphPlayer& player,
    uvw::runtime::avatar::AvatarInstance& avatar,
    IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) {

    if (!validateSinkAndPriority(sink, priority, errorOut)) {
        return false;
    }

    player.stop();
    if (!avatar.poseState().resetToBindPose()) {
        setError(errorOut, "Failed to reset AvatarInstance RuntimePoseState to BindPose.");
        return false;
    }
    return resetToBindPose(sink, priority, errorOut);
}

bool OvertePoseBridge::stepClipAnimation(
    uvw::runtime::avatar::AnimationPlayer& player,
    float deltaSeconds,
    uvw::runtime::avatar::AvatarInstance& avatar,
    IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) {

    if (!validateSinkAndPriority(sink, priority, errorOut)) {
        return false;
    }
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) {
        setError(errorOut, "Animation deltaSeconds must be finite and non-negative.");
        return false;
    }
    if (!player.clip()) {
        setError(errorOut, "AnimationPlayer has no clip assigned.");
        return false;
    }

    if (player.isPlaying()) {
        if (!player.update(deltaSeconds, avatar)) {
            setError(errorOut, "AnimationPlayer failed to evaluate clip onto AvatarInstance.");
            return false;
        }
        return applyPose(avatar.poseState(), sink, priority, errorOut);
    }

    if (_hasActivePose) {
        return true;
    }
    if (!player.evaluateCurrentPose(avatar)) {
        setError(errorOut, "AnimationPlayer failed to evaluate paused clip onto AvatarInstance.");
        return false;
    }
    return applyPose(avatar.poseState(), sink, priority, errorOut);
}

bool OvertePoseBridge::stopClipAnimation(
    uvw::runtime::avatar::AnimationPlayer& player,
    uvw::runtime::avatar::AvatarInstance& avatar,
    IOverteJointStateSink& sink,
    float priority,
    std::string* errorOut) {

    if (!validateSinkAndPriority(sink, priority, errorOut)) {
        return false;
    }

    player.stop();
    if (!avatar.poseState().resetToBindPose()) {
        setError(errorOut, "Failed to reset AvatarInstance RuntimePoseState to BindPose.");
        return false;
    }
    return resetToBindPose(sink, priority, errorOut);
}

} // namespace uvw::overte
