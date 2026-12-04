#include "uvw/avatar_animation/animation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace uvw::avatar_animation {
namespace {

constexpr float kEpsilon = 1.0e-6F;

[[nodiscard]] float clamp01(float value) {
    return std::clamp(value, 0.0F, 1.0F);
}

[[nodiscard]] Vec3 lerp(Vec3 a, Vec3 b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t
    };
}

[[nodiscard]] float dot(Quat a, Quat b) {
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

[[nodiscard]] Vec3 sample_vec3(
    const std::vector<Vec3Keyframe>& keys,
    float time,
    Vec3 fallback) {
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
    if (span <= kEpsilon) {
        return upper->value;
    }
    return lerp(lower->value, upper->value, clamp01((time - lower->time) / span));
}

[[nodiscard]] Quat sample_quat(
    const std::vector<QuatKeyframe>& keys,
    float time,
    Quat fallback) {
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
    if (span <= kEpsilon) {
        return normalized(upper->value);
    }
    return slerp(lower->value, upper->value, (time - lower->time) / span);
}

[[nodiscard]] float sanitize_time(float time, float duration, PlaybackMode mode) {
    if (!std::isfinite(time) || duration <= kEpsilon || !std::isfinite(duration)) {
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
    if (!std::isfinite(clip.duration) || clip.duration < 0.0F) {
        return false;
    }

    output = bind_pose;
    const float sample_time = sanitize_time(time_seconds, clip.duration, mode);

    for (const JointTrack& track : clip.tracks) {
        if (track.joint >= output.size()) {
            return false;
        }
        Transform& transform = output[track.joint];
        transform.translation = sample_vec3(
            track.translations, sample_time, transform.translation);
        transform.rotation = sample_quat(
            track.rotations, sample_time, transform.rotation);
        transform.scale = sample_vec3(
            track.scales, sample_time, transform.scale);
    }
    return true;
}

void blend_poses(const Pose& a, const Pose& b, float weight_b, Pose& output) {
    const float weight = clamp01(std::isfinite(weight_b) ? weight_b : 0.0F);
    const std::size_t count = std::max(a.size(), b.size());
    output.resize(count);

    for (std::size_t i = 0; i < count; ++i) {
        if (i >= a.size()) {
            output[i] = b[i];
            continue;
        }
        if (i >= b.size()) {
            output[i] = a[i];
            continue;
        }
        output[i].translation = lerp(a[i].translation, b[i].translation, weight);
        output[i].rotation = slerp(a[i].rotation, b[i].rotation, weight);
        output[i].scale = lerp(a[i].scale, b[i].scale, weight);
    }
}

} // namespace uvw::avatar_animation
