#include "uvw/avatar_animation/animation.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>
#include <utility>

namespace uvw::avatar_animation {
namespace {

constexpr float kEpsilon = 1.0e-6F;

[[nodiscard]] float clamp01(float value) {
    return std::clamp(value, 0.0F, 1.0F);
}

[[nodiscard]] bool finite(Vec3 value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] float dot(Quat a, Quat b) {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

[[nodiscard]] bool finite_nonzero(Quat value) {
    const float length_squared = dot(value, value);
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z) && std::isfinite(value.w) &&
           std::isfinite(length_squared) && length_squared > kEpsilon * kEpsilon;
}

[[nodiscard]] bool valid_vec3_keys(
    const std::vector<Vec3Keyframe>& keys, float duration) {
    float previous_time = -1.0F;
    for (const auto& key : keys) {
        if (!std::isfinite(key.time) || key.time < 0.0F ||
            key.time > duration || key.time <= previous_time || !finite(key.value)) {
            return false;
        }
        previous_time = key.time;
    }
    return true;
}

[[nodiscard]] bool valid_quat_keys(
    const std::vector<QuatKeyframe>& keys, float duration) {
    float previous_time = -1.0F;
    for (const auto& key : keys) {
        if (!std::isfinite(key.time) || key.time < 0.0F ||
            key.time > duration || key.time <= previous_time ||
            !finite_nonzero(key.value)) {
            return false;
        }
        previous_time = key.time;
    }
    return true;
}

[[nodiscard]] Vec3 lerp(Vec3 a, Vec3 b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

[[nodiscard]] Vec3 sample_vec3(
    const std::vector<Vec3Keyframe>& keys, float time, Vec3 fallback) {
    if (keys.empty()) {
        return fallback;
    }
    if (time <= keys.front().time) {
        return keys.front().value;
    }
    if (time >= keys.back().time) {
        return keys.back().value;
    }

    const auto upper = std::upper_bound(
        keys.begin(), keys.end(), time,
        [](float value, const Vec3Keyframe& key) { return value < key.time; });
    const auto lower = upper - 1;
    const float span = upper->time - lower->time;
    return lerp(lower->value, upper->value, (time - lower->time) / span);
}

[[nodiscard]] Quat sample_quat(
    const std::vector<QuatKeyframe>& keys, float time, Quat fallback) {
    if (keys.empty()) {
        return normalized(fallback);
    }
    if (time <= keys.front().time) {
        return normalized(keys.front().value);
    }
    if (time >= keys.back().time) {
        return normalized(keys.back().value);
    }

    const auto upper = std::upper_bound(
        keys.begin(), keys.end(), time,
        [](float value, const QuatKeyframe& key) { return value < key.time; });
    const auto lower = upper - 1;
    const float span = upper->time - lower->time;
    return slerp(lower->value, upper->value, (time - lower->time) / span);
}

[[nodiscard]] float sanitize_time(float time, float duration, PlaybackMode mode) {
    if (duration <= kEpsilon) {
        return 0.0F;
    }
    if (mode == PlaybackMode::Clamp) {
        return std::clamp(time, 0.0F, duration);
    }
    float wrapped = std::fmod(time, duration);
    if (wrapped < 0.0F) {
        wrapped += duration;
    }
    return wrapped;
}

} // namespace

bool validate_clip(const AnimationClip& clip) {
    if (!std::isfinite(clip.duration) || clip.duration < 0.0F) {
        return false;
    }

    std::unordered_set<JointIndex> seen_joints;
    for (const JointTrack& track : clip.tracks) {
        if (!seen_joints.insert(track.joint).second ||
            !valid_vec3_keys(track.translations, clip.duration) ||
            !valid_quat_keys(track.rotations, clip.duration) ||
            !valid_vec3_keys(track.scales, clip.duration)) {
            return false;
        }
    }
    return true;
}

Quat normalized(Quat value) {
    const float length_squared = dot(value, value);
    if (!std::isfinite(length_squared) || length_squared <= kEpsilon * kEpsilon) {
        return {};
    }
    const float inverse_length = 1.0F / std::sqrt(length_squared);
    return {
        value.x * inverse_length,
        value.y * inverse_length,
        value.z * inverse_length,
        value.w * inverse_length
    };
}

Quat slerp(Quat a, Quat b, float t) {
    a = normalized(a);
    b = normalized(b);
    t = clamp01(t);

    float cosine = dot(a, b);
    if (cosine < 0.0F) {
        b = {-b.x, -b.y, -b.z, -b.w};
        cosine = -cosine;
    }

    if (cosine > 0.9995F) {
        return normalized({
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t,
            a.w + (b.w - a.w) * t
        });
    }

    cosine = std::clamp(cosine, -1.0F, 1.0F);
    const float angle = std::acos(cosine);
    const float sine = std::sin(angle);
    if (std::abs(sine) <= kEpsilon) {
        return a;
    }
    const float wa = std::sin((1.0F - t) * angle) / sine;
    const float wb = std::sin(t * angle) / sine;
    return normalized({
        a.x * wa + b.x * wb,
        a.y * wa + b.y * wb,
        a.z * wa + b.z * wb,
        a.w * wa + b.w * wb
    });
}

bool sample_clip(
    const AnimationClip& clip,
    float time_seconds,
    const Pose& bind_pose,
    Pose& output,
    PlaybackMode mode) {
    if (!validate_clip(clip) || !std::isfinite(time_seconds)) {
        return false;
    }

    Pose sampled = bind_pose;
    const float sample_time = sanitize_time(time_seconds, clip.duration, mode);

    for (const JointTrack& track : clip.tracks) {
        if (track.joint >= sampled.size()) {
            return false;
        }
        Transform& transform = sampled[track.joint];
        transform.translation = sample_vec3(
            track.translations, sample_time, transform.translation);
        transform.rotation = sample_quat(
            track.rotations, sample_time, transform.rotation);
        transform.scale = sample_vec3(
            track.scales, sample_time, transform.scale);
    }

    output = std::move(sampled);
    return true;
}

void blend_poses(const Pose& a, const Pose& b, float weight_b, Pose& output) {
    const float weight = clamp01(std::isfinite(weight_b) ? weight_b : 0.0F);
    const std::size_t count = std::max(a.size(), b.size());
    Pose blended(count);

    for (std::size_t i = 0; i < count; ++i) {
        if (i >= a.size()) {
            blended[i] = b[i];
            continue;
        }
        if (i >= b.size()) {
            blended[i] = a[i];
            continue;
        }
        blended[i].translation = lerp(a[i].translation, b[i].translation, weight);
        blended[i].rotation = slerp(a[i].rotation, b[i].rotation, weight);
        blended[i].scale = lerp(a[i].scale, b[i].scale, weight);
    }
    output = std::move(blended);
}

void blend_poses_masked(
    const Pose& base,
    const Pose& layer,
    const std::vector<float>& joint_mask,
    float layer_weight,
    Pose& output) {
    const float global_weight = clamp01(
        std::isfinite(layer_weight) ? layer_weight : 0.0F);
    const std::size_t count = std::max(base.size(), layer.size());
    Pose blended = base;
    blended.resize(count);

    for (std::size_t i = 0; i < count; ++i) {
        if (i >= layer.size()) {
            continue;
        }
        const Transform base_transform = i < base.size() ? base[i] : Transform{};
        const float mask = i < joint_mask.size() && std::isfinite(joint_mask[i])
            ? clamp01(joint_mask[i]) : 0.0F;
        const float weight = global_weight * mask;
        blended[i].translation = lerp(base_transform.translation, layer[i].translation, weight);
        blended[i].rotation = slerp(base_transform.rotation, layer[i].rotation, weight);
        blended[i].scale = lerp(base_transform.scale, layer[i].scale, weight);
    }
    output = std::move(blended);
}

AnimationStateMachine::AnimationStateMachine(
    std::vector<StateId> states,
    std::vector<AnimationTransition> transitions)
    : states_(std::move(states)), transitions_(std::move(transitions)) {
    std::unordered_set<StateId> unique_states;
    for (StateId state : states_) {
        if (!unique_states.insert(state).second) {
            states_.clear();
            transitions_.clear();
            return;
        }
    }

    for (const auto& transition : transitions_) {
        if (!contains_state(transition.from) || !contains_state(transition.to) ||
            transition.from == transition.to ||
            !std::isfinite(transition.blend_seconds) ||
            transition.blend_seconds < 0.0F) {
            states_.clear();
            transitions_.clear();
            return;
        }
    }

    for (std::size_t i = 0; i < transitions_.size(); ++i) {
        for (std::size_t j = i + 1; j < transitions_.size(); ++j) {
            if (transitions_[i].from == transitions_[j].from &&
                transitions_[i].to == transitions_[j].to) {
                states_.clear();
                transitions_.clear();
                return;
            }
        }
    }
}

bool AnimationStateMachine::contains_state(StateId state) const noexcept {
    return std::find(states_.begin(), states_.end(), state) != states_.end();
}

const AnimationTransition* AnimationStateMachine::find_transition(
    StateId from, StateId to) const noexcept {
    const auto found = std::find_if(
        transitions_.begin(), transitions_.end(),
        [from, to](const AnimationTransition& item) {
            return item.from == from && item.to == to;
        });
    return found == transitions_.end() ? nullptr : &(*found);
}

bool AnimationStateMachine::set_initial_state(StateId state) {
    if (!is_configured() || !contains_state(state)) {
        return false;
    }
    active_state_ = state;
    target_state_ = state;
    transition_elapsed_ = 0.0F;
    transition_duration_ = 0.0F;
    initialized_ = true;
    transitioning_ = false;
    return true;
}

bool AnimationStateMachine::request_transition(StateId target) {
    if (!initialized_ || transitioning_ || !contains_state(target)) {
        return false;
    }
    if (target == active_state_) {
        return true;
    }

    const AnimationTransition* transition = find_transition(active_state_, target);
    if (transition == nullptr) {
        return false;
    }

    target_state_ = target;
    transition_elapsed_ = 0.0F;
    transition_duration_ = transition->blend_seconds;
    transitioning_ = transition_duration_ > kEpsilon;
    if (!transitioning_) {
        active_state_ = target_state_;
    }
    return true;
}

void AnimationStateMachine::advance(float delta_seconds) {
    if (!transitioning_ || !std::isfinite(delta_seconds) || delta_seconds <= 0.0F) {
        return;
    }
    transition_elapsed_ = std::min(
        transition_elapsed_ + delta_seconds, transition_duration_);
    if (transition_elapsed_ >= transition_duration_) {
        active_state_ = target_state_;
        transition_elapsed_ = transition_duration_;
        transitioning_ = false;
    }
}

bool AnimationStateMachine::is_configured() const noexcept {
    return !states_.empty();
}

bool AnimationStateMachine::is_transitioning() const noexcept {
    return transitioning_;
}

StateId AnimationStateMachine::active_state() const noexcept {
    return active_state_;
}

StateId AnimationStateMachine::target_state() const noexcept {
    return target_state_;
}

float AnimationStateMachine::blend_weight() const noexcept {
    if (!transitioning_) {
        return 0.0F;
    }
    return transition_duration_ <= kEpsilon
        ? 1.0F
        : clamp01(transition_elapsed_ / transition_duration_);
}

} // namespace uvw::avatar_animation
