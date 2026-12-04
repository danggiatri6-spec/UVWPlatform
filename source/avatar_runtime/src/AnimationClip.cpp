#include "uvw/runtime/avatar/AnimationClip.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace uvw::runtime::avatar {

namespace {

float normalizeSampleTime(float timeSeconds, float durationSeconds, bool looping) noexcept {
    if (durationSeconds <= 0.0f || !std::isfinite(timeSeconds)) {
        return 0.0f;
    }
    if (looping) {
        float t = std::fmod(timeSeconds, durationSeconds);
        if (t < 0.0f) {
            t += durationSeconds;
        }
        return t;
    }
    return std::clamp(timeSeconds, 0.0f, durationSeconds);
}

glm::vec3 sampleVec3Track(const std::vector<KeyframeVec3>& keys, float t, const glm::vec3& fallback) noexcept {
    if (keys.empty()) {
        return fallback;
    }
    if (keys.size() == 1 || t <= keys.front().time) {
        return keys.front().value;
    }
    if (t >= keys.back().time) {
        return keys.back().value;
    }
    for (std::size_t i = 0; i + 1 < keys.size(); ++i) {
        const auto& k0 = keys[i];
        const auto& k1 = keys[i + 1];
        if (t >= k0.time && t <= k1.time) {
            const float span = k1.time - k0.time;
            if (span <= 1e-6f) {
                return k1.value;
            }
            const float alpha = (t - k0.time) / span;
            return glm::mix(k0.value, k1.value, alpha);
        }
    }
    return keys.back().value;
}

glm::quat sampleQuatTrack(const std::vector<KeyframeQuat>& keys, float t, const glm::quat& fallback) noexcept {
    if (keys.empty()) {
        return fallback;
    }
    if (keys.size() == 1 || t <= keys.front().time) {
        return glm::normalize(keys.front().value);
    }
    if (t >= keys.back().time) {
        return glm::normalize(keys.back().value);
    }
    for (std::size_t i = 0; i + 1 < keys.size(); ++i) {
        const auto& k0 = keys[i];
        const auto& k1 = keys[i + 1];
        if (t >= k0.time && t <= k1.time) {
            const float span = k1.time - k0.time;
            if (span <= 1e-6f) {
                return glm::normalize(k1.value);
            }
            const float alpha = (t - k0.time) / span;
            glm::quat q0 = glm::normalize(k0.value);
            glm::quat q1 = glm::normalize(k1.value);
            if (glm::dot(q0, q1) < 0.0f) {
                q1 = -q1;
            }
            return glm::normalize(glm::slerp(q0, q1, alpha));
        }
    }
    return glm::normalize(keys.back().value);
}

} // namespace


namespace {

bool finiteVec3(const glm::vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool validVec3Keys(const std::vector<KeyframeVec3>& keys, float duration) noexcept {
    float previous = -1.0f;
    for (const auto& key : keys) {
        if (!std::isfinite(key.time) || key.time < 0.0f ||
            key.time > duration || key.time <= previous || !finiteVec3(key.value)) {
            return false;
        }
        previous = key.time;
    }
    return true;
}

bool validQuatKeys(const std::vector<KeyframeQuat>& keys, float duration) noexcept {
    float previous = -1.0f;
    for (const auto& key : keys) {
        const glm::quat& q = key.value;
        const float lengthSquared = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
        if (!std::isfinite(key.time) || key.time < 0.0f ||
            key.time > duration || key.time <= previous ||
            !std::isfinite(q.x) || !std::isfinite(q.y) ||
            !std::isfinite(q.z) || !std::isfinite(q.w) ||
            !std::isfinite(lengthSquared) || lengthSquared <= 1.0e-12f) {
            return false;
        }
        previous = key.time;
    }
    return true;
}

} // namespace

bool validateAnimationClip(const AnimationClip& clip) {
    if (!std::isfinite(clip.durationSeconds) || clip.durationSeconds < 0.0f) {
        return false;
    }

    if (!validVec3Keys(clip.rootMotionTranslations, clip.durationSeconds)) return false;

    std::unordered_set<uvw::avatar::BoneID> seenBones;
    for (const BoneTrack& track : clip.tracks) {
        if (track.targetBoneId == uvw::avatar::kInvalidBoneID ||
            !seenBones.insert(track.targetBoneId).second ||
            !validVec3Keys(track.translations, clip.durationSeconds) ||
            !validQuatKeys(track.rotations, clip.durationSeconds) ||
            !validVec3Keys(track.scales, clip.durationSeconds)) {
            return false;
        }
    }
    return true;
}

glm::vec3 AnimationClip::sampleRootMotionTranslation(
    const AnimationClip& clip, float timeSeconds, bool looping) noexcept {
    if (clip.rootMotionTranslations.empty() || !std::isfinite(timeSeconds)) return glm::vec3(0.0f);
    if (!looping || clip.durationSeconds <= 0.0f) {
        const float t = normalizeSampleTime(timeSeconds, clip.durationSeconds, false);
        return sampleVec3Track(clip.rootMotionTranslations, t, glm::vec3(0.0f));
    }
    const double duration = static_cast<double>(clip.durationSeconds);
    const double cycles = std::floor(static_cast<double>(timeSeconds) / duration);
    const double wrapped = static_cast<double>(timeSeconds) - cycles * duration;
    const glm::vec3 start = sampleVec3Track(clip.rootMotionTranslations, 0.0f, glm::vec3(0.0f));
    const glm::vec3 cycleEnd = sampleVec3Track(
        clip.rootMotionTranslations, clip.durationSeconds, start);
    const glm::vec3 sample = sampleVec3Track(
        clip.rootMotionTranslations, static_cast<float>(wrapped), start);
    return start + static_cast<float>(cycles) * (cycleEnd - start) + (sample - start);
}

float AnimationClip::wrapTime(float timeSeconds, bool looping) const noexcept {
    return normalizeSampleTime(timeSeconds, durationSeconds, looping);
}

void AnimationClip::sampleTrack(
    const BoneTrack& track,
    float timeSeconds,
    float durationSeconds,
    bool looping,
    uvw::avatar::Transform& inOutTransform) noexcept {
    const float t = normalizeSampleTime(timeSeconds, durationSeconds, looping);
    inOutTransform.translation = sampleVec3Track(track.translations, t, inOutTransform.translation);
    inOutTransform.rotation = sampleQuatTrack(track.rotations, t, inOutTransform.rotation);
    inOutTransform.scale = sampleVec3Track(track.scales, t, inOutTransform.scale);
}

} // namespace uvw::runtime::avatar
