#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace uvw::avatar_animation {

using JointIndex = std::uint32_t;
using StateId = std::uint32_t;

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

// Rejects malformed clips before sampling: non-finite/negative duration,
// unordered or out-of-range key times, duplicate joints, and invalid quaternions.
[[nodiscard]] bool validate_clip(const AnimationClip& clip);

[[nodiscard]] bool sample_clip(
    const AnimationClip& clip,
    float time_seconds,
    const Pose& bind_pose,
    Pose& output,
    PlaybackMode mode = PlaybackMode::Loop);

void blend_poses(const Pose& a, const Pose& b, float weight_b, Pose& output);

// Per-joint masked blend. Missing mask entries are treated as zero weight.
// Each mask value is multiplied by the global layer weight.
void blend_poses_masked(
    const Pose& base, const Pose& layer, const std::vector<float>& joint_mask,
    float layer_weight, Pose& output);

[[nodiscard]] Quat normalized(Quat value);
[[nodiscard]] Quat slerp(Quat a, Quat b, float t);

// A small deterministic state machine. It owns no clips or poses: the caller
// maps active/target state IDs to clips and evaluates/blends their sampled poses.
struct AnimationTransition {
    StateId from{0};
    StateId to{0};
    float blend_seconds{0.0F};
};

class AnimationStateMachine {
public:
    explicit AnimationStateMachine(std::vector<StateId> states = {},
                                   std::vector<AnimationTransition> transitions = {});

    [[nodiscard]] bool set_initial_state(StateId state);
    [[nodiscard]] bool request_transition(StateId target);
    void advance(float delta_seconds);

    [[nodiscard]] bool is_configured() const noexcept;
    [[nodiscard]] bool is_transitioning() const noexcept;
    [[nodiscard]] StateId active_state() const noexcept;
    [[nodiscard]] StateId target_state() const noexcept;
    [[nodiscard]] float blend_weight() const noexcept;

private:
    [[nodiscard]] bool contains_state(StateId state) const noexcept;
    [[nodiscard]] const AnimationTransition* find_transition(
        StateId from, StateId to) const noexcept;

    std::vector<StateId> states_;
    std::vector<AnimationTransition> transitions_;
    StateId active_state_{0};
    StateId target_state_{0};
    float transition_elapsed_{0.0F};
    float transition_duration_{0.0F};
    bool initialized_{false};
    bool transitioning_{false};
};

} // namespace uvw::avatar_animation
