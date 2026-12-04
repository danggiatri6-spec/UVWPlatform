#include "uvw/import/AnimationRetargeter.hpp"
#include <cmath>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <glm/gtc/quaternion.hpp>
namespace uvw::import {
namespace {
void diagnostic(AnimationRetargetResult& out, DiagnosticSeverity severity, const char* code, std::string message) {
    out.diagnostics.push_back({severity, code, std::move(message)});
}
glm::vec3 divideSafe(const glm::vec3& a, const glm::vec3& b) noexcept {
    return glm::vec3(std::abs(b.x) > 1.0e-6f ? a.x / b.x : 1.0f,
                     std::abs(b.y) > 1.0e-6f ? a.y / b.y : 1.0f,
                     std::abs(b.z) > 1.0e-6f ? a.z / b.z : 1.0f);
}
float quaternionLength(const glm::quat& q) noexcept {
    return std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
}
glm::vec3 rotateVector(const glm::quat& rotation, const glm::vec3& value) noexcept {
    const glm::vec3 imaginary(rotation.x, rotation.y, rotation.z);
    return value + 2.0f * glm::cross(imaginary, glm::cross(imaginary, value) + rotation.w * value);
}
}
bool SkeletonProfile::validate() const {
    if (joints.empty() || joints.size() > 4096) return false;
    std::unordered_set<uvw::avatar::BoneID> seen;
    for (std::size_t i = 0; i < joints.size(); ++i) {
        const auto& joint = joints[i];
        if (joint.name.empty() || joint.parentIndex >= static_cast<std::int32_t>(i) ||
            joint.parentIndex < -1 || !joint.restLocal.isFinite() ||
            !joint.restLocal.hasValidScale() || !joint.restLocal.isValidRotation() ||
            !std::isfinite(joint.sourceToCanonicalRotation.w) ||
            !std::isfinite(joint.sourceToCanonicalRotation.x) ||
            !std::isfinite(joint.sourceToCanonicalRotation.y) ||
            !std::isfinite(joint.sourceToCanonicalRotation.z)) return false;
        const float correctionLength = quaternionLength(joint.sourceToCanonicalRotation);
        if (!std::isfinite(correctionLength) || correctionLength <= 1.0e-6f) return false;
        if (joint.canonicalBoneId != uvw::avatar::kInvalidBoneID &&
            !seen.insert(joint.canonicalBoneId).second) return false;
    }
    return true;
}
SkeletonProfile makeBvhSkeletonProfile(const std::vector<BvhSourceJoint>& sourceJoints) {
    SkeletonProfile profile;
    profile.joints.reserve(sourceJoints.size());
    for (const auto& source : sourceJoints) {
        SkeletonProfileJoint joint;
        joint.name = source.name;
        joint.parentIndex = source.parentIndex;
        joint.canonicalBoneId = source.canonicalBoneId;
        joint.restLocal.translation = source.offsetMeters;
        joint.restLocal.rotation = glm::quat(1, 0, 0, 0);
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
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-SOURCE-CLIP", "Source animation clip failed validation.");
        return out;
    }
    if (!sourceSkeleton.validate()) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-SOURCE-SKELETON",
                   "Source skeleton profile is invalid or contains duplicate canonical BoneIDs.");
        return out;
    }
    if (!targetAvatar.bindPose.isValid() ||
        targetAvatar.bindPose.jointCount() != targetAvatar.deformSkeleton.jointCount() ||
        !std::isfinite(options.translationScale) || options.translationScale <= 0.0f) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-TARGET", "Target bind pose or retarget translation scale is invalid.");
        return out;
    }
    std::unordered_map<uvw::avatar::BoneID, const SkeletonProfileJoint*> sourceByBone;
    for (const auto& joint : sourceSkeleton.joints)
        if (joint.canonicalBoneId != uvw::avatar::kInvalidBoneID) sourceByBone.emplace(joint.canonicalBoneId, &joint);
    out.animation.clipId = sourceAnimation.clipId;
    out.animation.displayName = sourceAnimation.displayName;
    out.animation.durationSeconds = sourceAnimation.durationSeconds;
    out.animation.tracks.reserve(sourceAnimation.tracks.size());
    for (const auto& sourceTrack : sourceAnimation.tracks) {
        const auto sourceIt = sourceByBone.find(sourceTrack.targetBoneId);
        const auto targetJoint = targetAvatar.canonicalRig.findJoint(sourceTrack.targetBoneId);
        if (sourceIt == sourceByBone.end() || targetJoint < 0 ||
            static_cast<std::size_t>(targetJoint) >= targetAvatar.bindPose.jointCount()) {
            diagnostic(out, DiagnosticSeverity::Warning, "RETARGET-BONE-SKIPPED",
                       "A source animation track has no explicit source-to-target canonical bone mapping.");
            continue;
        }
        const auto& sourceJoint = *sourceIt->second;
        const auto& targetBind = targetAvatar.bindPose.localTransform(targetJoint);
        const glm::quat sourceRestRotation = glm::normalize(sourceJoint.restLocal.rotation);
        const glm::quat axisCorrection = glm::normalize(sourceJoint.sourceToCanonicalRotation);
        const glm::quat inverseCorrection = glm::inverse(axisCorrection);
        uvw::runtime::avatar::BoneTrack targetTrack;
        targetTrack.targetBoneId = sourceTrack.targetBoneId;
        targetTrack.rotations.reserve(sourceTrack.rotations.size());
        for (const auto& key : sourceTrack.rotations) {
            const glm::quat sourceDelta = glm::normalize(glm::inverse(sourceRestRotation) * glm::normalize(key.value));
            const glm::quat canonicalDelta = glm::normalize(axisCorrection * sourceDelta * inverseCorrection);
            targetTrack.rotations.push_back({key.time, glm::normalize(targetBind.rotation * canonicalDelta)});
        }
        if (options.retargetTranslations && !sourceTrack.translations.empty()) {
            const glm::vec3 sourceOrigin = sourceTrack.translations.front().value;
            targetTrack.translations.reserve(sourceTrack.translations.size());
            for (const auto& key : sourceTrack.translations) {
                const glm::vec3 delta = rotateVector(axisCorrection, key.value - sourceOrigin);
                targetTrack.translations.push_back({key.time, targetBind.translation + delta * options.translationScale});
            }
        }
        if (options.retargetScales && !sourceTrack.scales.empty()) {
            const glm::vec3 sourceBase = sourceTrack.scales.front().value;
            targetTrack.scales.reserve(sourceTrack.scales.size());
            for (const auto& key : sourceTrack.scales)
                targetTrack.scales.push_back({key.time, targetBind.scale * divideSafe(key.value, sourceBase)});
        }
        if (!targetTrack.translations.empty() || !targetTrack.rotations.empty() || !targetTrack.scales.empty())
            out.animation.tracks.push_back(std::move(targetTrack));
    }
    if (out.animation.tracks.empty()) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-NO-TRACKS", "No animation tracks could be mapped onto the target avatar.");
        return out;
    }
    if (!uvw::runtime::avatar::validateAnimationClip(out.animation)) {
        diagnostic(out, DiagnosticSeverity::Error, "RETARGET-OUTPUT", "Retargeted animation failed runtime clip validation.");
        out.animation.tracks.clear();
        return out;
    }
    out.success = true;
    return out;
}
} // namespace uvw::import
