#pragma once
#include <vector>
#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include <uvw/runtime/avatar/SkeletonProfile.hpp>
#include "BvhAnimationImporter.hpp"
#include "ImportDiagnostics.hpp"
#include "SkeletonProfile.hpp"
namespace uvw::import {
struct AnimationRetargetOptions {
    float translationScale = 1.0f;
    bool retargetTranslations = true;
    bool retargetScales = false;
    uvw::runtime::avatar::TranslationReferenceMode translationReference = uvw::runtime::avatar::TranslationReferenceMode::FirstKey;
    uvw::avatar::BoneID rootBoneId = uvw::avatar::CanonicalBones::Hips;
    // Rotation mapping the declared source coordinate basis into the target/UVW basis.
    glm::quat sourceToTargetCoordinateRotation{1.0f, 0.0f, 0.0f, 0.0f};
};
struct AnimationRetargetResult {
    bool success = false;
    uvw::runtime::avatar::AnimationClip animation;
    std::vector<ImportDiagnostic> diagnostics;
};
/// Converts the BVH importer's preserved hierarchy into the format-independent profile.
/// BVH has no standard rest orientation; callers may supply calibrated local rest rotations.
[[nodiscard]] SkeletonProfile makeBvhSkeletonProfile(const std::vector<BvhSourceJoint>& sourceJoints);
class AnimationRetargeter {
public:
    [[nodiscard]] AnimationRetargetResult retarget(
        const uvw::runtime::avatar::AnimationClip& sourceAnimation,
        const SkeletonProfile& sourceSkeleton,
        const uvw::asset::AvatarAsset& targetAvatar,
        const AnimationRetargetOptions& options = {}) const;
};
} // namespace uvw::import
