#pragma once

#include <memory>
#include <vector>

#include "AnimationGraph.hpp"
#include "AvatarInstance.hpp"

namespace uvw::runtime::avatar {

/// Drives a canonical-BoneID animation graph directly into an AvatarInstance.
/// The graph and clips are immutable during playback; pose state remains per instance.
class AnimationGraphPlayer {
public:
    /// Replaces the graph and clip set only when the complete configuration is valid.
    bool setGraph(
        AnimationGraph graph,
        std::vector<std::shared_ptr<const AnimationClip>> clips,
        bool looping = true);

    void play() noexcept { _playing = _configured; }
    void pause() noexcept { _playing = false; }
    void stop() noexcept;
    void setTime(float timeSeconds) noexcept;
    void setSpeed(float speed) noexcept;
    void setLooping(bool looping) noexcept { _looping = looping; }

    [[nodiscard]] bool isConfigured() const noexcept { return _configured; }
    [[nodiscard]] bool isPlaying() const noexcept { return _playing; }
    [[nodiscard]] bool isLooping() const noexcept { return _looping; }
    [[nodiscard]] float currentTime() const noexcept { return _currentTime; }
    [[nodiscard]] float speed() const noexcept { return _playbackSpeed; }
    [[nodiscard]] float duration() const noexcept { return _duration; }

    bool update(float deltaSeconds, AvatarInstance& target);
    bool evaluateCurrentPose(AvatarInstance& target) const;

    /// Returns accumulated world-space root displacement once, then clears it.
    [[nodiscard]] bool consumeRootMotionDelta(glm::vec3& outTranslation) noexcept;

private:
    [[nodiscard]] float normalizeTime(float timeSeconds) const noexcept;

    AnimationGraph _graph;
    std::vector<std::shared_ptr<const AnimationClip>> _clips;
    float _duration = 0.0f;
    float _currentTime = 0.0f;
    double _rootMotionElapsed = 0.0;
    glm::vec3 _pendingRootMotionTranslation{0.0f};
    bool _hasPendingRootMotion = false;
    float _playbackSpeed = 1.0f;
    bool _looping = true;
    bool _playing = false;
    bool _configured = false;
};

} // namespace uvw::runtime::avatar
