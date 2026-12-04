#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <uvw/avatar/CanonicalBoneTable.generated.hpp>
#include <uvw/avatar/MathTypes.hpp>

namespace uvw::runtime::avatar {

struct KeyframeVec3 {
    float time = 0.0f;
    glm::vec3 value{0.0f, 0.0f, 0.0f};
};

struct KeyframeQuat {
    float time = 0.0f;
    glm::quat value{1.0f, 0.0f, 0.0f, 0.0f};
};

/// Keyframe animation track keyed by stable Canonical BoneID (decoupled from JointIndex order).
struct BoneTrack {
    uvw::avatar::BoneID targetBoneId = uvw::avatar::kInvalidBoneID;
    std::vector<KeyframeVec3> translations;
    std::vector<KeyframeQuat> rotations;
    std::vector<KeyframeVec3> scales;
};

/// Canonical BoneID-based keyframe animation clip playable on any compatible AvatarInstance.
class AnimationClip {
public:
    std::string clipId;
    std::string displayName;
    float durationSeconds = 0.0f;

    std::vector<BoneTrack> tracks;
    // World/model-space displacement extracted from the root bone, consumed separately by the world controller.
    std::vector<KeyframeVec3> rootMotionTranslations;

    /// Samples cumulative root displacement. Looping clips accumulate cycle displacement for unwrapped time.
    [[nodiscard]] static glm::vec3 sampleRootMotionTranslation(
        const AnimationClip& clip, float timeSeconds, bool looping) noexcept;

    /// Sample a single track into `inOutTransform` (only channels with keyframes are overwritten).
    static void sampleTrack(
        const BoneTrack& track,
        float timeSeconds,
        float durationSeconds,
        bool looping,
        uvw::avatar::Transform& inOutTransform) noexcept;

    [[nodiscard]] float wrapTime(float timeSeconds, bool looping) const noexcept;
};

/// Validates duration, stable BoneIDs, finite values, ordered key times, and quaternions.
[[nodiscard]] bool validateAnimationClip(const AnimationClip& clip);

} // namespace uvw::runtime::avatar
