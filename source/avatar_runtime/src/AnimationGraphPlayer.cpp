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
    _looping = looping;
    _playing = false;
    _configured = true;
    return true;
}

void AnimationGraphPlayer::stop() noexcept {
    _playing = false;
    _currentTime = 0.0f;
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
    }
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
        const float nextTime = _currentTime + deltaSeconds * _playbackSpeed;
        if (!_looping && _duration > 0.0f &&
            ((_playbackSpeed >= 0.0f && nextTime >= _duration) ||
             (_playbackSpeed < 0.0f && nextTime <= 0.0f))) {
            _currentTime = std::clamp(nextTime, 0.0f, _duration);
            _playing = false;
        } else {
            _currentTime = normalizeTime(nextTime);
        }
    }
    return evaluateCurrentPose(target);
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

    AnimationLocalPose bindPose = asset->bindPose.localTransforms();
    AnimationLocalPose candidate;
    if (!evaluateAnimationGraph(
            _graph, _clips, _currentTime, _looping,
            asset->canonicalRig, bindPose, candidate)) {
        return false;
    }

    auto& poseState = target.poseState();
    AnimationLocalPose previous;
    previous.reserve(poseState.jointCount());
    for (std::size_t i = 0; i < poseState.jointCount(); ++i) {
        previous.push_back(poseState.localTransform(static_cast<uvw::avatar::JointIndex>(i)));
    }

    for (std::size_t i = 0; i < candidate.size(); ++i) {
        if (!poseState.setLocalTransform(
                static_cast<uvw::avatar::JointIndex>(i), candidate[i])) {
            for (std::size_t restore = 0; restore < previous.size(); ++restore) {
                poseState.setLocalTransform(
                    static_cast<uvw::avatar::JointIndex>(restore), previous[restore]);
            }
            (void)poseState.evaluateModelPose();
            (void)poseState.computeSkinMatrices();
            return false;
        }
    }

    if (!poseState.evaluateModelPose() || !poseState.computeSkinMatrices()) {
        for (std::size_t i = 0; i < previous.size(); ++i) {
            poseState.setLocalTransform(
                static_cast<uvw::avatar::JointIndex>(i), previous[i]);
        }
        (void)poseState.evaluateModelPose();
        (void)poseState.computeSkinMatrices();
        return false;
    }
    return true;
}

} // namespace uvw::runtime::avatar
