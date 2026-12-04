#pragma once
#include <vector>
#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include "BvhAnimationImporter.hpp"
#include "ImportDiagnostics.hpp"
#include "SkeletonProfile.hpp"
namespace uvw::import {
struct AnimationRetargetOptions {
    float translationScale = 1.0f;
    bool retargetTranslations = true;
    bool retargetScales = false;
};
struct AnimationRetargetResult {
    bool success = false;
    uvw::runtime::avatar::AnimationClip animation;
    std::vector<ImportDiagnostic> diagnostics;
};
/// Converts the BVH importer's preserved hierarchy into the format-independent profile.
/// BVH does not encode a rest orientation, so each local rest rotation is identity.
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
