#include "uvw/import/AnimationRetargeter.hpp"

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
        joint.sourceToCanonicalRotation = source.sourceToCanonicalRotation;
        joint.isDeforming = source.canonicalBoneId != uvw::avatar::kInvalidBoneID;
        joint.isHelper = !joint.isDeforming;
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
    if (!targetAvatar.bindPose.isValid() ||
        targetAvatar.bindPose.jointCount() != targetAvatar.deformSkeleton.jointCount() ||
        !std::isfinite(options.translationScale) || options.translationScale < 0.0f) {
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
        if (sourceJoint.parentIndex < 0) {
            sourceModelRest.push_back(sourceJoint.restLocal);
        } else {
            sourceModelRest.push_back(uvw::avatar::Transform::compose(
                sourceModelRest[static_cast<std::size_t>(sourceJoint.parentIndex)],
                sourceJoint.restLocal));
        }

        if (sourceJoint.canonicalBoneId == uvw::avatar::kInvalidBoneID) continue;

        std::int32_t ancestor = sourceJoint.parentIndex;
        while (ancestor >= 0 &&
               sourceSkeleton.joints[static_cast<std::size_t>(ancestor)].canonicalBoneId ==
                   uvw::avatar::kInvalidBoneID) {
            ancestor = sourceSkeleton.joints[static_cast<std::size_t>(ancestor)].parentIndex;
        }

        uvw::runtime::avatar::SkeletonProfileBone bone;
        bone.boneId = sourceJoint.canonicalBoneId;
        bone.restLocal = sourceJoint.restLocal;
        bone.sourceToCanonicalRotation = sourceJoint.sourceToCanonicalRotation;
        bone.segmentLengthMeters = ancestor < 0
            ? (sourceJoint.parentIndex < 0 ? 1.0f : glm::length(sourceModelRest[i].translation))
            : glm::length(sourceModelRest[i].translation -
                sourceModelRest[static_cast<std::size_t>(ancestor)].translation);
        sourceBones.push_back(std::move(bone));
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
        sourceAnimation, sourceProfile, targetProfile, runtimeOptions);
    out.animation = result.clip;
    for (const auto& message : result.diagnostics) {
        diagnostic(out, result.success ? DiagnosticSeverity::Warning : DiagnosticSeverity::Error,
                   result.success ? "RETARGET-BONE-SKIPPED" : "RETARGET-FAILED", message);
    }
    out.success = result.success;
    return out;
}

} // namespace uvw::import
