#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>

namespace uvw::runtime::avatar {

/// Per-canonical-bone rest data used to transfer motion between unlike skeletons.
/// Profiles are immutable after construction by convention and are cheap to copy.
struct SkeletonProfileBone {
    uvw::avatar::BoneID boneId = uvw::avatar::kInvalidBoneID;
    uvw::avatar::Transform restLocal{};
    float segmentLengthMeters = 0.0f;
    /// Converts source-local motion axes into the UVW canonical local frame.
    glm::quat sourceToCanonicalRotation{1.0f, 0.0f, 0.0f, 0.0f};
};

class SkeletonProfile {
public:
    /// Builds a profile from a validated skeleton and its explicit canonical binding.
    [[nodiscard]] static bool build(
        const uvw::avatar::SkeletonDefinition& skeleton,
        const uvw::avatar::CanonicalRigBinding& binding,
        SkeletonProfile& outProfile,
        std::string* errorOut = nullptr);

    /// Validates and builds a profile from already measured per-bone data.
    [[nodiscard]] static bool buildFromBones(
        std::vector<SkeletonProfileBone> bones,
        SkeletonProfile& outProfile,
        std::string* errorOut = nullptr);

    [[nodiscard]] static bool buildFromAvatarAsset(
        const uvw::asset::AvatarAsset& asset,
        SkeletonProfile& outProfile,
        std::string* errorOut = nullptr);

    [[nodiscard]] const SkeletonProfileBone* find(uvw::avatar::BoneID boneId) const noexcept;
    [[nodiscard]] const std::vector<SkeletonProfileBone>& bones() const noexcept { return _bones; }
    [[nodiscard]] bool empty() const noexcept { return _bones.empty(); }

private:
    std::vector<SkeletonProfileBone> _bones;
    std::unordered_map<uvw::avatar::BoneID, std::size_t> _indexByBone;
};

enum class TranslationReferenceMode : std::uint8_t {
    RestPose = 0,   ///< Keys contain absolute local translations (glTF-style).
    FirstKey = 1,   ///< Keys contain offsets from the first sample (common BVH-style).
    RootMotionOnly = 2, ///< Transfer translation on rootBoneId only.
    Disabled = 3    ///< Do not transfer translation channels..
};

struct AnimationRetargetOptions {
    /// Canonical root whose translation represents whole-body locomotion.
    uvw::avatar::BoneID rootBoneId = uvw::avatar::CanonicalBones::Hips;
    /// BVH/root motion is often authored in source body units; this factor can
    /// be changed by the caller without changing the source clip.
    float rootTranslationScale = 1.0f;
    bool scaleRootTranslation = false;
    bool retargetTranslations = true;
    TranslationReferenceMode translationReference = TranslationReferenceMode::RestPose;
    bool retargetRotations = true;
    bool retargetScales = false;
    float minSegmentScale = 0.1f;
    float maxSegmentScale = 10.0f;
};

struct AnimationRetargetResult {
    bool success = false;
    AnimationClip clip;
    std::vector<std::string> diagnostics;
    std::size_t mappedTrackCount = 0;
    std::size_t skippedTrackCount = 0;
};

/// Retargets local-space animation deltas from source rest pose to target rest pose.
/// Bone identity is explicit Canonical BoneID; names are never guessed.
class AnimationRetargeter {
public:
    [[nodiscard]] static AnimationRetargetResult retarget(
        const AnimationClip& sourceClip,
        const SkeletonProfile& sourceProfile,
        const SkeletonProfile& targetProfile,
        const AnimationRetargetOptions& options = {});
};

} // namespace uvw::runtime::avatar
