#include "uvw/runtime/avatar/AnimationPlayer.hpp"

#include <cmath>
#include <utility>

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
    if (!_clip || !validateAnimationClip(*_clip) || !target.canUseAnimation()) {
        return false;
    }

    const auto asset = target.asset();
    if (!asset || !asset->bindPose.isValid()) {
        return false;
    }

    std::vector<uvw::avatar::Transform> candidate = asset->bindPose.localTransforms();
    const float sampleTime = _clip->wrapTime(_currentTime, _looping);
    for (const BoneTrack& track : _clip->tracks) {
        const uvw::avatar::JointIndex joint = asset->canonicalRig.findJoint(track.targetBoneId);
        if (joint == uvw::avatar::kInvalidJointIndex) {
            continue;
        }
        if (joint < 0 || static_cast<std::size_t>(joint) >= candidate.size()) {
            return false;
        }
        AnimationClip::sampleTrack(
            track, sampleTime, _clip->durationSeconds, false,
            candidate[static_cast<std::size_t>(joint)]);
    }

    return target.poseState().applyLocalPose(candidate);
}

} // namespace uvw::runtime::avatar
