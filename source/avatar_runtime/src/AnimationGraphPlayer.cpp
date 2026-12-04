#include "uvw/runtime/avatar/AnimationGraphPlayer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace uvw::runtime::avatar {

bool AnimationGraphPlayer::setGraph(
    AnimationGraph graph,
    std::vector<std::shared_ptr<const AnimationClip>> clips,
    bool looping) {
    if (!validateAnimationGraph(graph, clips)) {
        return false;
    }

    float duration = 0.0f;
    for (const auto& clip : clips) {
        if (clip) {
            duration = std::max(duration, clip->durationSeconds);
        }
    }

    _graph = std::move(graph);
    _clips = std::move(clips);
    _duration = duration;
    _currentTime = 0.0f;
    _rootMotionElapsed = 0.0;
    _pendingRootMotionTranslation = glm::vec3(0.0f);
    _hasPendingRootMotion = false;
    _looping = looping;
    _playing = false;
    _configured = true;
    return true;
}

void AnimationGraphPlayer::stop() noexcept {
    _playing = false;
    _currentTime = 0.0f;
    _rootMotionElapsed = 0.0;
}

float AnimationGraphPlayer::normalizeTime(float timeSeconds) const noexcept {
    if (!std::isfinite(timeSeconds) || _duration <= 0.0f) {
        return 0.0f;
    }
    if (!_looping) {
        return std::clamp(timeSeconds, 0.0f, _duration);
    }
    float wrapped = std::fmod(timeSeconds, _duration);
    if (wrapped < 0.0f) wrapped += _duration;
    return wrapped;
}

void AnimationGraphPlayer::setTime(float timeSeconds) noexcept {
    if (std::isfinite(timeSeconds)) {
        _currentTime = normalizeTime(timeSeconds);
        _rootMotionElapsed = _looping ? static_cast<double>(timeSeconds) : static_cast<double>(_currentTime);
    }
}

void AnimationGraphPlayer::setLooping(bool looping) noexcept {
    if (_looping == looping) return;
    _looping = looping;
    _rootMotionElapsed = static_cast<double>(_currentTime);
}

void AnimationGraphPlayer::setSpeed(float speed) noexcept {
    if (std::isfinite(speed)) {
        _playbackSpeed = speed;
    }
}

bool AnimationGraphPlayer::update(float deltaSeconds, AvatarInstance& target) {
    if (!_configured || !target.canUseAnimation() || !std::isfinite(deltaSeconds)) {
        return false;
    }

    if (_playing) {
        const double previousElapsed = _rootMotionElapsed;
        const double nextElapsed = previousElapsed +
            static_cast<double>(deltaSeconds) * static_cast<double>(_playbackSpeed);
        if (!_looping && _duration > 0.0f) {
            _rootMotionElapsed = std::clamp(nextElapsed, 0.0, static_cast<double>(_duration));
            if ((_playbackSpeed >= 0.0f && nextElapsed >= _duration) ||
                (_playbackSpeed < 0.0f && nextElapsed <= 0.0)) {
                _playing = false;
            }
        } else {
            _rootMotionElapsed = nextElapsed;
        }
        _currentTime = normalizeTime(static_cast<float>(_rootMotionElapsed));

        glm::vec3 before(0.0f), after(0.0f);
        if (!evaluateAnimationGraphRootMotion(
                _graph, _clips, static_cast<float>(previousElapsed), _looping, before) ||
            !evaluateAnimationGraphRootMotion(
                _graph, _clips, static_cast<float>(_rootMotionElapsed), _looping, after)) {
            return false;
        }
        const glm::vec3 delta = after - before;
        if (glm::dot(delta, delta) > 1.0e-12f) {
            _pendingRootMotionTranslation += delta;
            _hasPendingRootMotion = true;
        }
    }
    return evaluateCurrentPose(target);
}

bool AnimationGraphPlayer::consumeRootMotionDelta(glm::vec3& outTranslation) noexcept {
    if (!_hasPendingRootMotion) return false;
    outTranslation = _pendingRootMotionTranslation;
    _pendingRootMotionTranslation = glm::vec3(0.0f);
    _hasPendingRootMotion = false;
    return true;
}

bool AnimationGraphPlayer::evaluateCurrentPose(AvatarInstance& target) const {
    if (!_configured || !target.canUseAnimation()) {
        return false;
    }

    const auto asset = target.asset();
    if (!asset || !asset->bindPose.isValid() ||
        asset->bindPose.jointCount() != target.poseState().jointCount()) {
        return false;
    }

    AnimationLocalPose candidate;
    if (!evaluateAnimationGraph(
            _graph, _clips, _currentTime, _looping,
            asset->canonicalRig, asset->bindPose.localTransforms(), candidate)) {
        return false;
    }
    return target.poseState().applyLocalPose(candidate);
}

} // namespace uvw::runtime::avatar
