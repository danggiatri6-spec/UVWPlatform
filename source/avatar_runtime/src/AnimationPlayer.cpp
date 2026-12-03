#include "uvw/runtime/avatar/AnimationPlayer.hpp"

#include <cmath>

namespace uvw::runtime::avatar {

void AnimationPlayer::setClip(std::shared_ptr<const AnimationClip> clip, bool looping) noexcept {
    _clip = std::move(clip);
    _looping = looping;
    _currentTime = 0.0f;
}

void AnimationPlayer::setTime(float timeSeconds) noexcept {
    if (!std::isfinite(timeSeconds)) {
        return;
    }
    if (_clip) {
        _currentTime = _clip->wrapTime(timeSeconds, _looping);
    } else {
        _currentTime = (timeSeconds >= 0.0f) ? timeSeconds : 0.0f;
    }
}

bool AnimationPlayer::update(float deltaSeconds, AvatarInstance& target) {
    if (!_clip || !target.canUseAnimation()) {
        return false;
    }
    if (_playing && std::isfinite(deltaSeconds)) {
        const float nextTime = _currentTime + deltaSeconds * _playbackSpeed;
        if (!_looping && _clip->durationSeconds > 0.0f && nextTime >= _clip->durationSeconds) {
            _currentTime = _clip->durationSeconds;
            _playing = false;
        } else {
            _currentTime = _clip->wrapTime(nextTime, _looping);
        }
    }
    return evaluateCurrentPose(target);
}

bool AnimationPlayer::evaluateCurrentPose(AvatarInstance& target) const {
    if (!_clip || !target.canUseAnimation()) {
        return false;
    }

    auto& pose = target.poseState();
    for (const auto& track : _clip->tracks) {
        const uvw::avatar::JointIndex jIdx = pose.findJoint(track.targetBoneId);
        if (jIdx == uvw::avatar::kInvalidJointIndex) {
            continue;
        }
        uvw::avatar::Transform tx = pose.localTransform(jIdx);
        AnimationClip::sampleTrack(track, _currentTime, _clip->durationSeconds, _looping, tx);
        pose.setLocalTransform(jIdx, tx);
    }

    return pose.evaluateModelPose() && pose.computeSkinMatrices();
}

} // namespace uvw::runtime::avatar
