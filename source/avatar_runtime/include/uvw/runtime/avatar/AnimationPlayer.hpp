#pragma once

#include <memory>

#include "AnimationClip.hpp"
#include "AvatarInstance.hpp"

namespace uvw::runtime::avatar {

/// Plays an AnimationClip onto any AvatarInstance that supports animationRetargeting.
class AnimationPlayer {
public:
    void setClip(std::shared_ptr<const AnimationClip> clip, bool looping = true) noexcept;
    [[nodiscard]] const std::shared_ptr<const AnimationClip>& clip() const noexcept { return _clip; }

    void play() noexcept { _playing = true; }
    void pause() noexcept { _playing = false; }
    void stop() noexcept {
        _playing = false;
        _currentTime = 0.0f;
    }

    void setTime(float timeSeconds) noexcept;
    void setSpeed(float speed) noexcept { _playbackSpeed = speed; }
    void setLooping(bool looping) noexcept { _looping = looping; }

    [[nodiscard]] bool isPlaying() const noexcept { return _playing; }
    [[nodiscard]] bool isLooping() const noexcept { return _looping; }
    [[nodiscard]] float currentTime() const noexcept { return _currentTime; }
    [[nodiscard]] float speed() const noexcept { return _playbackSpeed; }

    /// Advances playback by deltaSeconds and evaluates the sampled pose onto `target`.
    /// Returns false if target cannot use animation or has no valid clip.
    bool update(float deltaSeconds, AvatarInstance& target);

    /// Samples the current time onto `target` without advancing playback time.
    bool evaluateCurrentPose(AvatarInstance& target) const;

private:
    std::shared_ptr<const AnimationClip> _clip;
    float _currentTime = 0.0f;
    float _playbackSpeed = 1.0f;
    bool _looping = true;
    bool _playing = false;
};

} // namespace uvw::runtime::avatar
