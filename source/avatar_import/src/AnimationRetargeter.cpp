#include "uvw/import/AnimationRetargeter.hpp"

#include <algorithm>

#include <cmath>
#include <unordered_set>
#include <utility>

#include <glm/gtc/quaternion.hpp>
#include <uvw/runtime/avatar/SkeletonProfile.hpp>

namespace uvw::import {
namespace {

void diagnostic(
    AnimationRetargetResult& out,
    DiagnosticSeverity severity,
    const char* code,
    std::string message) {
    out.diagnostics.push_back({severity, code, std::move(message)});
}

} // namespace

bool SkeletonProfile::validate() const {
    if (joints.empty() || joints.size() > 4096 ||
        !std::isfinite(translationUnitToMeters) || translationUnitToMeters <= 0.0f) return false;
    std::unordered_set<uvw::avatar::BoneID> seen;
    std::unordered_set<std::int32_t> sourceIndices;
    for (std::size_t i = 0; i < joints.size(); ++i) {
        const auto& joint = joints[i];
        if (joint.name.empty() || joint.parentIndex >= static_cast<std::int32_t>(i) ||
            joint.parentIndex < -1 || !joint.restLocal.isFinite() ||
            !joint.restLocal.hasValidScale() || !joint.restLocal.isValidRotation() ||
            !std::isfinite(joint.segmentLengthMeters) || joint.segmentLengthMeters < 0.0f) return false;
        if (joint.sourceIndex >= 0 && !sourceIndices.insert(joint.sourceIndex).second) return false;
        if (joint.hasRestModel && !joint.restModel.isFinite()) return false;
        if (joint.hasInverseBindMatrix) {
            for (int column = 0; column < 4; ++column)
                for (int row = 0; row < 4; ++row)
                    if (!std::isfinite(joint.inverseBindMatrix[column][row])) return false;
        }
        const float correctionLength = glm::dot(
            joint.sourceToCanonicalRotation, joint.sourceToCanonicalRotation);
        if (!std::isfinite(correctionLength) || correctionLength <= 1.0e-12f) return false;
        if (joint.canonicalBoneId != uvw::avatar::kInvalidBoneID &&
            !seen.insert(joint.canonicalBoneId).second) return false;
    }
    return true;
}

SkeletonProfile makeBvhSkeletonProfile(const std::vector<BvhSourceJoint>& sourceJoints) {
    SkeletonProfile profile;
    profile.sourceFormat = SourceSkeletonFormat::Bvh;
    profile.coordinateSystem = SourceCoordinateSystem::BvhUnspecified;
    // Offsets and motion channels are already converted to meters by the importer.
    profile.translationUnitToMeters = 1.0f;
    profile.joints.reserve(sourceJoints.size());
    for (std::size_t i = 0; i < sourceJoints.size(); ++i) {
        const auto& source = sourceJoints[i];
        SkeletonProfileJoint joint;
        joint.sourceIndex = static_cast<std::int32_t>(i);
        joint.name = source.name;
        joint.parentIndex = source.parentIndex;
        joint.canonicalBoneId = source.canonicalBoneId;
        joint.restLocal.translation = source.offsetMeters;
        joint.restLocal.rotation = source.restLocalRotation;
        joint.hasExplicitRestRotation = source.hasExplicitRestRotation;
        joint.hasExplicitAxisCorrection = source.hasExplicitAxisCorrection;
        joint.sourceToCanonicalRotation = source.sourceToCanonicalRotation;
        joint.restModel = joint.parentIndex < 0
            ? joint.restLocal
            : uvw::avatar::Transform::compose(
                profile.joints[static_cast<std::size_t>(joint.parentIndex)].restModel,
                joint.restLocal);
        joint.hasRestModel = true;
        std::int32_t ancestor = joint.parentIndex;
        while (ancestor >= 0 &&
               sourceJoints[static_cast<std::size_t>(ancestor)].canonicalBoneId ==
                   uvw::avatar::kInvalidBoneID) {
            ancestor = sourceJoints[static_cast<std::size_t>(ancestor)].parentIndex;
        }
        joint.segmentLengthMeters = ancestor < 0
            ? (joint.parentIndex < 0 ? 1.0f : glm::length(joint.restModel.translation))
            : glm::length(joint.restModel.translation -
                profile.joints[static_cast<std::size_t>(ancestor)].restModel.translation);
        profile.joints.push_back(std::move(joint));
    }
    return profile;
}

AnimationRetargetResult AnimationRetargeter::retarget(
    const uvw::runtime::avatar::AnimationClip& sourceAnimation,
    const SkeletonProfile& sourceSkeleton,
    const uvw::asset::AvatarAsset& targetAvatar,
    const AnimationRetargetOptions& options) const {
    AnimationRetargetResult out;
    if (!uvw::runtime::avatar::validateAnimationClip(sourceAnimation)) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-SOURCE-CLIP",
                   "Source animation clip failed validation.");
        return out;
    }
    if (!sourceSkeleton.validate()) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-SOURCE-SKELETON",
                   "Source skeleton profile is invalid or contains duplicate canonical BoneIDs.");
        return out;
    }
    const float coordinateRotationLength = glm::dot(
        options.sourceToTargetCoordinateRotation, options.sourceToTargetCoordinateRotation);
    if (!targetAvatar.bindPose.isValid() ||
        targetAvatar.bindPose.jointCount() != targetAvatar.deformSkeleton.jointCount() ||
        !std::isfinite(options.translationScale) || options.translationScale < 0.0f ||
        !std::isfinite(coordinateRotationLength) || coordinateRotationLength <= 1.0e-12f) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-TARGET",
                   "Target bind pose or retarget translation scale is invalid.");
        return out;
    }

    std::vector<uvw::runtime::avatar::SkeletonProfileBone> sourceBones;
    sourceBones.reserve(sourceSkeleton.joints.size());
    std::vector<uvw::avatar::Transform> sourceModelRest;
    sourceModelRest.reserve(sourceSkeleton.joints.size());

    for (std::size_t i = 0; i < sourceSkeleton.joints.size(); ++i) {
        const auto& sourceJoint = sourceSkeleton.joints[i];
        sourceModelRest.push_back(sourceJoint.hasRestModel
            ? sourceJoint.restModel
            : (sourceJoint.parentIndex < 0
                ? sourceJoint.restLocal
                : uvw::avatar::Transform::compose(
                    sourceModelRest[static_cast<std::size_t>(sourceJoint.parentIndex)],
                    sourceJoint.restLocal)));
    }

    std::vector<uvw::avatar::Transform> targetModelRest;
    targetModelRest.reserve(targetAvatar.deformSkeleton.jointCount());
    for (std::size_t i = 0; i < targetAvatar.deformSkeleton.jointCount(); ++i) {
        const auto& joint = targetAvatar.deformSkeleton.joint(static_cast<uvw::avatar::JointIndex>(i));
        if (joint.parentIndex == uvw::avatar::kInvalidJointIndex) {
            targetModelRest.push_back(joint.localBindTransform);
        } else if (joint.parentIndex >= 0 && static_cast<std::size_t>(joint.parentIndex) < i) {
            targetModelRest.push_back(uvw::avatar::Transform::compose(
                targetModelRest[static_cast<std::size_t>(joint.parentIndex)],
                joint.localBindTransform));
        } else {
            diagnostic(out, DiagnosticSeverity::Error, "RETARGET-TARGET-HIERARCHY",
                       "Target skeleton is not in parent-before-child order.");
            return out;
        }
    }
    const glm::quat coordinateRotation = glm::normalize(options.sourceToTargetCoordinateRotation);

    // Canonical animation tracks are local to their glTF/BVH node. Fold static
    // non-canonical helper ancestors into both the source rest transform and keys
    // so helper nodes do not disappear when the runtime profile is canonicalized.
    uvw::runtime::avatar::AnimationClip adjustedSourceAnimation = sourceAnimation;
    for (auto& track : adjustedSourceAnimation.tracks) {
        std::size_t sourceIndex = sourceSkeleton.joints.size();
        for (std::size_t i = 0; i < sourceSkeleton.joints.size(); ++i) {
            if (sourceSkeleton.joints[i].canonicalBoneId == track.targetBoneId) {
                sourceIndex = i;
                break;
            }
        }
        if (sourceIndex == sourceSkeleton.joints.size()) continue;

        std::vector<std::size_t> helperChain;
        std::int32_t cursor = sourceSkeleton.joints[sourceIndex].parentIndex;
        while (cursor >= 0 &&
               sourceSkeleton.joints[static_cast<std::size_t>(cursor)].canonicalBoneId ==
                   uvw::avatar::kInvalidBoneID) {
            helperChain.push_back(static_cast<std::size_t>(cursor));
            cursor = sourceSkeleton.joints[static_cast<std::size_t>(cursor)].parentIndex;
        }
        uvw::avatar::Transform helperPrefix;
        for (auto it = helperChain.rbegin(); it != helperChain.rend(); ++it) {
            helperPrefix = uvw::avatar::Transform::compose(
                helperPrefix, sourceSkeleton.joints[*it].restLocal);
        }
        if (helperChain.empty()) continue;

        for (auto& key : track.rotations) {
            key.value = glm::normalize(helperPrefix.rotation * key.value);
        }
        for (auto& key : track.translations) {
            key.value = helperPrefix.translation +
                helperPrefix.rotation * (helperPrefix.scale * key.value);
        }
        for (auto& key : track.scales) key.value *= helperPrefix.scale;
    }

    for (std::size_t i = 0; i < sourceSkeleton.joints.size(); ++i) {
        const auto& sourceJoint = sourceSkeleton.joints[i];
        if (sourceJoint.canonicalBoneId == uvw::avatar::kInvalidBoneID) continue;

        std::int32_t ancestor = sourceJoint.parentIndex;
        std::vector<std::size_t> localChain{i};
        while (ancestor >= 0 &&
               sourceSkeleton.joints[static_cast<std::size_t>(ancestor)].canonicalBoneId ==
                   uvw::avatar::kInvalidBoneID) {
            localChain.push_back(static_cast<std::size_t>(ancestor));
            ancestor = sourceSkeleton.joints[static_cast<std::size_t>(ancestor)].parentIndex;
        }
        std::reverse(localChain.begin(), localChain.end());
        uvw::avatar::Transform effectiveRestLocal;
        for (const auto chainIndex : localChain) {
            effectiveRestLocal = uvw::avatar::Transform::compose(
                effectiveRestLocal, sourceSkeleton.joints[chainIndex].restLocal);
        }

        uvw::runtime::avatar::SkeletonProfileBone bone;
        bone.boneId = sourceJoint.canonicalBoneId;
        bone.restLocal = effectiveRestLocal;
        bone.sourceToCanonicalRotation = sourceJoint.sourceToCanonicalRotation;
        const glm::quat identityRotation(1, 0, 0, 0);
        const bool hasNonIdentityManualCorrection =
            std::abs(glm::dot(glm::normalize(sourceJoint.sourceToCanonicalRotation), identityRotation)) <
                1.0f - 1.0e-6f;
        if (!sourceJoint.hasExplicitAxisCorrection && !hasNonIdentityManualCorrection) {
            const auto targetJointIndex = targetAvatar.canonicalRig.findJoint(sourceJoint.canonicalBoneId);
            if (targetJointIndex != uvw::avatar::kInvalidJointIndex) {
                if (targetJointIndex < 0 ||
                    static_cast<std::size_t>(targetJointIndex) >= targetModelRest.size()) {
                    diagnostic(out, DiagnosticSeverity::Error, "RETARGET-TARGET-BINDING",
                               "Target canonical binding references an out-of-range joint.");
                    return out;
                }
                // Convert the source bone's local delta through its full model-space
                // rest frame into the target bone's local frame. This accounts for
                // differing parent orientations and any folded helper ancestors.
                const glm::quat sourceBoneModelRest = glm::normalize(sourceModelRest[i].rotation);
                const glm::quat targetBoneModelRest = glm::normalize(
                    targetModelRest[static_cast<std::size_t>(targetJointIndex)].rotation);
                bone.sourceToCanonicalRotation = glm::normalize(
                    glm::inverse(targetBoneModelRest) * coordinateRotation * sourceBoneModelRest);
            }
        }
        // Translation channels use the same calibrated local basis as rotational deltas.
        bone.restLocal.translation = bone.sourceToCanonicalRotation * bone.restLocal.translation;
        bone.segmentLengthMeters = sourceJoint.segmentLengthMeters;
        if (bone.segmentLengthMeters <= 1.0e-6f) {
            bone.segmentLengthMeters = ancestor < 0
                ? 0.0f
                : glm::length(sourceModelRest[i].translation -
                    sourceModelRest[static_cast<std::size_t>(ancestor)].translation);
        }
        sourceBones.push_back(std::move(bone));
    }

    for (auto& track : adjustedSourceAnimation.tracks) {
        const auto bone = std::find_if(sourceBones.begin(), sourceBones.end(),
            [&](const auto& candidate) { return candidate.boneId == track.targetBoneId; });
        if (bone == sourceBones.end()) continue;
        for (auto& key : track.translations) {
            key.value = bone->sourceToCanonicalRotation * key.value;
        }
    }

    uvw::runtime::avatar::SkeletonProfile sourceProfile;
    uvw::runtime::avatar::SkeletonProfile targetProfile;
    std::string profileError;
    if (!uvw::runtime::avatar::SkeletonProfile::buildFromBones(
            std::move(sourceBones), sourceProfile, &profileError) ||
        !uvw::runtime::avatar::SkeletonProfile::buildFromAvatarAsset(
            targetAvatar, targetProfile, &profileError)) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-PROFILE",
                   "Unable to build source or target skeleton profile: " + profileError);
        return out;
    }

    uvw::runtime::avatar::AnimationRetargetOptions runtimeOptions;
    runtimeOptions.rootBoneId = options.rootBoneId;
    runtimeOptions.rootTranslationScale = options.translationScale;
    runtimeOptions.scaleRootTranslation = true;
    runtimeOptions.retargetTranslations = options.retargetTranslations;
    runtimeOptions.translationReference = options.translationReference;
    runtimeOptions.retargetScales = options.retargetScales;

    const auto result = uvw::runtime::avatar::AnimationRetargeter::retarget(
        adjustedSourceAnimation, sourceProfile, targetProfile, runtimeOptions);
    out.animation = result.clip;
    if (options.translationReference == uvw::runtime::avatar::TranslationReferenceMode::RootMotionOnly) {
        const auto rootJoint = targetAvatar.canonicalRig.findJoint(options.rootBoneId);
        const glm::quat rootModelRotation = rootJoint == uvw::avatar::kInvalidJointIndex
            ? glm::quat(1, 0, 0, 0)
            : glm::normalize(targetModelRest[static_cast<std::size_t>(rootJoint)].rotation);
        for (auto& track : out.animation.tracks) {
            if (track.targetBoneId != options.rootBoneId || track.translations.empty()) continue;
            const glm::vec3 reference = track.translations.front().value;
            out.animation.rootMotionTranslations.reserve(track.translations.size());
            for (const auto& key : track.translations) {
                out.animation.rootMotionTranslations.push_back({
                    key.time, rootModelRotation * (key.value - reference)
                });
            }
            track.translations.clear();
        }
        out.animation.tracks.erase(
            std::remove_if(out.animation.tracks.begin(), out.animation.tracks.end(),
                [](const auto& track) {
                    return track.translations.empty() && track.rotations.empty() && track.scales.empty();
                }),
            out.animation.tracks.end());
        if (!uvw::runtime::avatar::validateAnimationClip(out.animation)) {
            diagnostic(out, DiagnosticSeverity::Error, "RETARGET-ROOT-MOTION",
                       "Extracted root motion failed animation clip validation.");
            return out;
        }
    }
    for (const auto& message : result.diagnostics) {
        diagnostic(out, result.success ? DiagnosticSeverity::Warning : DiagnosticSeverity::Error,
                   result.success ? "RETARGET-BONE-SKIPPED" : "RETARGET-FAILED", message);
    }
    out.success = result.success;
    return out;
}

} // namespace uvw::import
