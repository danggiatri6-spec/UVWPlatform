#include "uvw/runtime/avatar/SkeletonProfile.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <glm/gtc/quaternion.hpp>

namespace uvw::runtime::avatar {
namespace {

bool validOptions(const AnimationRetargetOptions& options) noexcept {
    return options.rootBoneId != uvw::avatar::kInvalidBoneID &&
        std::isfinite(options.rootTranslationScale) && options.rootTranslationScale >= 0.0f &&
        std::isfinite(options.minSegmentScale) &&
        std::isfinite(options.maxSegmentScale) &&
        options.minSegmentScale > 0.0f &&
        options.maxSegmentScale >= options.minSegmentScale &&
        (options.translationReference == TranslationReferenceMode::RestPose ||
         options.translationReference == TranslationReferenceMode::FirstKey ||
         options.translationReference == TranslationReferenceMode::RootMotionOnly ||
         options.translationReference == TranslationReferenceMode::Disabled);
}

glm::vec3 safeScaleRatio(const glm::vec3& value, const glm::vec3& rest) noexcept {
    return {
        std::abs(rest.x) > 1.0e-6f ? value.x / rest.x : 1.0f,
        std::abs(rest.y) > 1.0e-6f ? value.y / rest.y : 1.0f,
        std::abs(rest.z) > 1.0e-6f ? value.z / rest.z : 1.0f
    };
}

} // namespace

bool SkeletonProfile::build(
    const uvw::avatar::SkeletonDefinition& skeleton,
    const uvw::avatar::CanonicalRigBinding& binding,
    SkeletonProfile& outProfile,
    std::string* errorOut) {
    SkeletonProfile candidate;
    if (skeleton.isEmpty()) {
        if (errorOut) *errorOut = "Skeleton is empty";
        return false;
    }

    // Source motion skeletons are often partial (for example, a BVH without
    // fingers/toes). Do not call CanonicalRigBinding::validate here because
    // that validator intentionally enforces the target avatar's required Core rig.
    for (const auto& bone : uvw::avatar::CanonicalBoneRegistry::allBones()) {
        const auto jointIndex = binding.findJoint(bone.id);
        if (jointIndex != uvw::avatar::kInvalidJointIndex &&
            (jointIndex < 0 || static_cast<std::size_t>(jointIndex) >= skeleton.jointCount())) {
            if (errorOut) *errorOut = "Canonical binding contains an out-of-range joint index";
            return false;
        }
    }
    for (const auto& custom : binding.customBones()) {
        if (custom.jointIndex < 0 ||
            static_cast<std::size_t>(custom.jointIndex) >= skeleton.jointCount()) {
            if (errorOut) *errorOut = "Custom bone binding contains an out-of-range joint index";
            return false;
        }
    }

    std::vector<uvw::avatar::Transform> modelRest;
    modelRest.reserve(skeleton.jointCount());
    for (std::size_t i = 0; i < skeleton.jointCount(); ++i) {
        const auto& joint = skeleton.joint(static_cast<uvw::avatar::JointIndex>(i));
        if (joint.parentIndex == uvw::avatar::kInvalidJointIndex) {
            modelRest.push_back(joint.localBindTransform);
        } else if (joint.parentIndex >= 0 &&
                   static_cast<std::size_t>(joint.parentIndex) < i) {
            modelRest.push_back(uvw::avatar::Transform::compose(
                modelRest[static_cast<std::size_t>(joint.parentIndex)],
                joint.localBindTransform));
        } else {
            if (errorOut) *errorOut = "Skeleton hierarchy is not parent-before-child";
            return false;
        }
    }

    candidate._bones.reserve(skeleton.jointCount());
    for (std::size_t i = 0; i < skeleton.jointCount(); ++i) {
        const auto jointIndex = static_cast<uvw::avatar::JointIndex>(i);
        const auto boneId = binding.findBone(jointIndex);
        if (boneId == uvw::avatar::kInvalidBoneID) {
            continue;
        }
        if (binding.findJoint(boneId) != jointIndex) {
            if (errorOut) *errorOut = "Canonical rig binding is not one-to-one";
            return false;
        }
        const auto& joint = skeleton.joint(jointIndex);
        if (!joint.localBindTransform.isFinite() ||
            !joint.localBindTransform.hasValidScale() ||
            !joint.localBindTransform.isValidRotation()) {
            if (errorOut) *errorOut = "Mapped joint has an invalid bind transform: " + joint.name;
            return false;
        }

        SkeletonProfileBone entry;
        entry.boneId = boneId;
        entry.restLocal = joint.localBindTransform;
        // Measure between this joint and its nearest canonically mapped ancestor.
        // This deliberately skips source-only helper joints so different helper
        // hierarchies do not distort limb-length ratios.
        uvw::avatar::JointIndex ancestor = joint.parentIndex;
        while (ancestor >= 0 &&
               binding.findBone(ancestor) == uvw::avatar::kInvalidBoneID) {
            ancestor = skeleton.joint(ancestor).parentIndex;
        }
        entry.segmentLengthMeters = ancestor < 0
            ? (joint.parentIndex < 0 ? 1.0f : glm::length(modelRest[i].translation))
            : glm::length(modelRest[i].translation -
                modelRest[static_cast<std::size_t>(ancestor)].translation);
        if (!std::isfinite(entry.segmentLengthMeters)) {
            if (errorOut) *errorOut = "Mapped joint has a non-finite segment length: " + joint.name;
            return false;
        }
        if (candidate._indexByBone.contains(boneId)) {
            if (errorOut) *errorOut = "Duplicate Canonical BoneID in profile";
            return false;
        }
        candidate._indexByBone.emplace(boneId, candidate._bones.size());
        candidate._bones.push_back(std::move(entry));
    }

    if (candidate._bones.empty()) {
        if (errorOut) *errorOut = "Skeleton profile contains no canonically mapped joints";
        return false;
    }
    outProfile = std::move(candidate);
    if (errorOut) errorOut->clear();
    return true;
}

bool SkeletonProfile::buildFromBones(
    std::vector<SkeletonProfileBone> bones,
    SkeletonProfile& outProfile,
    std::string* errorOut) {
    SkeletonProfile candidate;
    candidate._bones.reserve(bones.size());
    for (auto& bone : bones) {
        const glm::quat& correction = bone.sourceToCanonicalRotation;
        const float correctionLength = glm::dot(correction, correction);
        if (bone.boneId == uvw::avatar::kInvalidBoneID ||
            !bone.restLocal.isFinite() || !bone.restLocal.hasValidScale() ||
            !bone.restLocal.isValidRotation() ||
            !std::isfinite(bone.segmentLengthMeters) || bone.segmentLengthMeters < 0.0f ||
            !std::isfinite(correctionLength) || correctionLength <= 1.0e-12f ||
            candidate._indexByBone.contains(bone.boneId)) {
            if (errorOut) *errorOut = "Profile bone data is invalid or contains duplicate BoneIDs";
            return false;
        }
        bone.sourceToCanonicalRotation = glm::normalize(bone.sourceToCanonicalRotation);
        candidate._indexByBone.emplace(bone.boneId, candidate._bones.size());
        candidate._bones.push_back(std::move(bone));
    }
    if (candidate._bones.empty()) {
        if (errorOut) *errorOut = "Skeleton profile contains no bones";
        return false;
    }
    outProfile = std::move(candidate);
    if (errorOut) errorOut->clear();
    return true;
}

bool SkeletonProfile::buildFromAvatarAsset(
    const uvw::asset::AvatarAsset& asset,
    SkeletonProfile& outProfile,
    std::string* errorOut) {
    return build(asset.deformSkeleton, asset.canonicalRig, outProfile, errorOut);
}

const SkeletonProfileBone* SkeletonProfile::find(uvw::avatar::BoneID boneId) const noexcept {
    const auto it = _indexByBone.find(boneId);
    return it == _indexByBone.end() ? nullptr : &_bones[it->second];
}

AnimationRetargetResult AnimationRetargeter::retarget(
    const AnimationClip& sourceClip,
    const SkeletonProfile& sourceProfile,
    const SkeletonProfile& targetProfile,
    const AnimationRetargetOptions& options) {
    AnimationRetargetResult result;
    if (!validateAnimationClip(sourceClip)) {
        result.diagnostics.emplace_back("Source animation clip failed validation");
        return result;
    }
    if (sourceProfile.empty() || targetProfile.empty() || !validOptions(options)) {
        result.diagnostics.emplace_back("Source/target profile or retarget options are invalid");
        return result;
    }

    result.clip.clipId = sourceClip.clipId;
    result.clip.displayName = sourceClip.displayName;
    result.clip.durationSeconds = sourceClip.durationSeconds;
    result.clip.tracks.reserve(sourceClip.tracks.size());

    for (const BoneTrack& sourceTrack : sourceClip.tracks) {
        const auto* sourceBone = sourceProfile.find(sourceTrack.targetBoneId);
        const auto* targetBone = targetProfile.find(sourceTrack.targetBoneId);
        if (!sourceBone || !targetBone) {
            ++result.skippedTrackCount;
            result.diagnostics.emplace_back(
                "Skipped unmapped source/target BoneID " + std::to_string(sourceTrack.targetBoneId));
            continue;
        }

        BoneTrack targetTrack;
        targetTrack.targetBoneId = sourceTrack.targetBoneId;

        if (options.retargetRotations) {
            targetTrack.rotations.reserve(sourceTrack.rotations.size());
            const glm::quat sourceRestInverse = glm::inverse(glm::normalize(sourceBone->restLocal.rotation));
            const glm::quat targetRest = glm::normalize(targetBone->restLocal.rotation);
            const glm::quat axisCorrection = glm::normalize(sourceBone->sourceToCanonicalRotation);
            const glm::quat inverseCorrection = glm::inverse(axisCorrection);
            for (const auto& key : sourceTrack.rotations) {
                // Extract source-local motion, convert its axes, then apply it in target rest space.
                const glm::quat sourceDelta = glm::normalize(sourceRestInverse * glm::normalize(key.value));
                const glm::quat canonicalDelta = glm::normalize(
                    axisCorrection * sourceDelta * inverseCorrection);
                glm::quat targetRotation = glm::normalize(targetRest * canonicalDelta);
                // q and -q encode the same orientation. Keep adjacent keys in one
                // hemisphere so interpolation follows the shortest continuous arc.
                if (!targetTrack.rotations.empty() &&
                    glm::dot(targetTrack.rotations.back().value, targetRotation) < 0.0f) {
                    targetRotation = -targetRotation;
                }
                targetTrack.rotations.push_back({key.time, targetRotation});
            }
        }

        const bool isRoot = sourceTrack.targetBoneId == options.rootBoneId;
        const bool modeAllowsTrack =
            options.translationReference != TranslationReferenceMode::Disabled &&
            (options.translationReference != TranslationReferenceMode::RootMotionOnly || isRoot);
        if (options.retargetTranslations && modeAllowsTrack && !sourceTrack.translations.empty()) {
            float ratio = 1.0f;
            if (isRoot) {
                ratio = options.scaleRootTranslation ? options.rootTranslationScale : 1.0f;
            } else if (sourceBone->segmentLengthMeters > 1.0e-6f) {
                ratio = targetBone->segmentLengthMeters / sourceBone->segmentLengthMeters;
                ratio = std::clamp(ratio, options.minSegmentScale, options.maxSegmentScale);
            }
            targetTrack.translations.reserve(sourceTrack.translations.size());
            const bool useFirstKey =
                options.translationReference == TranslationReferenceMode::FirstKey ||
                options.translationReference == TranslationReferenceMode::RootMotionOnly;
            const glm::vec3 sourceReference = useFirstKey
                ? sourceTrack.translations.front().value
                : sourceBone->restLocal.translation;
            for (const auto& key : sourceTrack.translations) {
                const glm::vec3 delta = key.value - sourceReference;
                targetTrack.translations.push_back({
                    key.time, targetBone->restLocal.translation + delta * ratio
                });
            }
        }

        if (options.retargetScales) {
            targetTrack.scales.reserve(sourceTrack.scales.size());
            for (const auto& key : sourceTrack.scales) {
                targetTrack.scales.push_back({
                    key.time,
                    targetBone->restLocal.scale * safeScaleRatio(key.value, sourceBone->restLocal.scale)
                });
            }
        }

        if (targetTrack.rotations.empty() && targetTrack.translations.empty() &&
            targetTrack.scales.empty()) {
            ++result.skippedTrackCount;
            continue;
        }
        result.clip.tracks.push_back(std::move(targetTrack));
        ++result.mappedTrackCount;
    }

    if (result.mappedTrackCount == 0 || !validateAnimationClip(result.clip)) {
        result.diagnostics.emplace_back("Retargeted clip has no valid mapped tracks");
        return result;
    }
    result.success = true;
    return result;
}

} // namespace uvw::runtime::avatar
