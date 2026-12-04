#include "uvw/runtime/avatar/SkeletonProfile.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

#include <glm/gtc/quaternion.hpp>

namespace uvw::runtime::avatar {
namespace {

bool finiteVec3(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool validOptions(const AnimationRetargetOptions& options) noexcept {
    return options.rootBoneId != uvw::avatar::kInvalidBoneID &&
        std::isfinite(options.rootTranslationScale) &&
        std::isfinite(options.minSegmentScale) &&
        std::isfinite(options.maxSegmentScale) &&
        options.minSegmentScale > 0.0f &&
        options.maxSegmentScale >= options.minSegmentScale;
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
    if (skeleton.isEmpty() || skeleton.hasDuplicateNames() ||
        !binding.validate(skeleton, nullptr)) {
        if (errorOut) *errorOut = "Skeleton or canonical rig binding is invalid";
        return false;
    }

    candidate._bones.reserve(skeleton.jointCount());
    for (std::size_t i = 0; i < skeleton.jointCount(); ++i) {
        const auto jointIndex = static_cast<uvw::avatar::JointIndex>(i);
        const auto boneId = binding.findBone(jointIndex);
        if (boneId == uvw::avatar::kInvalidBoneID) {
            continue;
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
        // The local offset is the segment from this joint's parent to this joint.
        // A root has no parent segment and therefore uses a neutral length.
        entry.segmentLengthMeters = joint.parentIndex < 0
            ? 1.0f
            : glm::length(joint.localBindTransform.translation);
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
            for (const auto& key : sourceTrack.rotations) {
                // Extract the source-local motion delta, then apply it in target rest space.
                const glm::quat sourceDelta = glm::normalize(sourceRestInverse * glm::normalize(key.value));
                targetTrack.rotations.push_back({
                    key.time, glm::normalize(targetRest * sourceDelta)
                });
            }
        } else {
            targetTrack.rotations = sourceTrack.rotations;
        }

        if (options.retargetTranslations) {
            float ratio = 1.0f;
            if (sourceTrack.targetBoneId == options.rootBoneId) {
                if (options.scaleRootTranslation) ratio = options.rootTranslationScale;
            } else if (sourceBone->segmentLengthMeters > 1.0e-6f) {
                ratio = targetBone->segmentLengthMeters / sourceBone->segmentLengthMeters;
            }
            ratio = std::clamp(ratio, options.minSegmentScale, options.maxSegmentScale);
            targetTrack.translations.reserve(sourceTrack.translations.size());
            for (const auto& key : sourceTrack.translations) {
                const glm::vec3 delta = key.value - sourceBone->restLocal.translation;
                targetTrack.translations.push_back({
                    key.time, targetBone->restLocal.translation + delta * ratio
                });
            }
        } else {
            targetTrack.translations = sourceTrack.translations;
        }

        if (options.retargetScales) {
            targetTrack.scales.reserve(sourceTrack.scales.size());
            for (const auto& key : sourceTrack.scales) {
                targetTrack.scales.push_back({
                    key.time,
                    targetBone->restLocal.scale * safeScaleRatio(key.value, sourceBone->restLocal.scale)
                });
            }
        } else {
            targetTrack.scales = sourceTrack.scales;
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
