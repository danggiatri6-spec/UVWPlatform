#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uvw::avatar_animation {

using JointIndex = std::uint32_t;

struct Vec3 {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
};

struct Quat {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float w{1.0F};
};

struct Transform {
    Vec3 translation{};
    Quat rotation{};
    Vec3 scale{1.0F, 1.0F, 1.0F};
};

using Pose = std::vector<Transform>;

struct Vec3Keyframe {
    float time{0.0F};
    Vec3 value{};
};

struct QuatKeyframe {
    float time{0.0F};
    Quat value{};
};

struct JointTrack {
    JointIndex joint{0};
    std::vector<Vec3Keyframe> translations;
    std::vector<QuatKeyframe> rotations;
    std::vector<Vec3Keyframe> scales;
};

struct AnimationClip {
    std::string name;
    float duration{0.0F};
    std::vector<JointTrack> tracks;
};

enum class PlaybackMode {
    Clamp,
    Loop
};

// Samples a clip into an output pose. Joints not animated by the clip retain
// their bind-pose transforms. The caller owns and may reuse the output buffer.
[[nodiscard]] bool sample_clip(
    const AnimationClip& clip,
    float time_seconds,
    const Pose& bind_pose,
    Pose& output,
    PlaybackMode mode = PlaybackMode::Loop);

// Blends matching local transforms. Missing joints in either pose use the
// corresponding transform from the other pose. The output size is max(a, b).
void blend_poses(const Pose& a, const Pose& b, float weight_b, Pose& output);

// Public for deterministic testing and reuse by import/retargeting adapters.
[[nodiscard]] Quat normalized(Quat value);
[[nodiscard]] Quat slerp(Quat a, Quat b, float t);

} // namespace uvw::avatar_animation
