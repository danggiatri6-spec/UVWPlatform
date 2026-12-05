#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>

#include <glm/glm.hpp>

#include "AvatarInstance.hpp"

namespace uvw::runtime::avatar {

/// Standard 15 Viseme indices (compatible with VRChat / Oculus LipSync / UVW spec).
enum class Viseme : std::uint8_t {
    Sil = 0,
    PP,
    FF,
    TH,
    DD,
    Kk,
    CH,
    SS,
    Nn,
    RR,
    Aa,
    E,
    Ih,
    Oh,
    Ou,
    Count,
};

[[nodiscard]] constexpr std::string_view visemeExpressionName(Viseme v) noexcept {
    switch (v) {
    case Viseme::Sil: return "viseme.sil";
    case Viseme::PP:  return "viseme.PP";
    case Viseme::FF:  return "viseme.FF";
    case Viseme::TH:  return "viseme.TH";
    case Viseme::DD:  return "viseme.DD";
    case Viseme::Kk:  return "viseme.kk";
    case Viseme::CH:  return "viseme.CH";
    case Viseme::SS:  return "viseme.SS";
    case Viseme::Nn:  return "viseme.nn";
    case Viseme::RR:  return "viseme.RR";
    case Viseme::Aa:  return "viseme.aa";
    case Viseme::E:   return "viseme.E";
    case Viseme::Ih:  return "viseme.ih";
    case Viseme::Oh:  return "viseme.oh";
    case Viseme::Ou:  return "viseme.ou";
    case Viseme::Count: break;
    }
    return "viseme.sil";
}

struct ProceduralBlinkConfig {
    float minIntervalSeconds = 2.5f;
    float maxIntervalSeconds = 5.5f;
    float blinkDurationSeconds = 0.18f;
    std::string blinkLeftExpressionId = "blink_left";
    std::string blinkRightExpressionId = "blink_right";
};

class ProceduralBlink {
public:
    explicit ProceduralBlink(ProceduralBlinkConfig config = {}) noexcept;

    void setConfig(const ProceduralBlinkConfig& config) noexcept { _config = config; }
    [[nodiscard]] const ProceduralBlinkConfig& config() const noexcept { return _config; }

    void triggerBlink() noexcept;
    void update(float deltaSeconds) noexcept;

    [[nodiscard]] float currentWeight() const noexcept { return _weight; }
    [[nodiscard]] bool isBlinking() const noexcept { return _blinking; }

private:
    ProceduralBlinkConfig _config;
    float _timeUntilNextBlink = 3.0f;
    float _blinkElapsed = 0.0f;
    float _weight = 0.0f;
    bool _blinking = false;
    std::uint32_t _rngState = 0x12345678u;
};

struct EyeGazeConfig {
    float maxPitchDegrees = 20.0f;
    float maxYawDegrees = 30.0f;
    float smoothingSpeed = 14.0f;
    float minSaccadeIntervalSeconds = 0.8f;
    float maxSaccadeIntervalSeconds = 2.5f;
    float maxSaccadeDegrees = 2.5f;
    std::string lidUpExpressionId = "lid_look_up";
    std::string lidDownExpressionId = "lid_look_down";
};

class EyeGazeController {
public:
    explicit EyeGazeController(EyeGazeConfig config = {}) noexcept;

    void setConfig(const EyeGazeConfig& config) noexcept { _config = config; }
    [[nodiscard]] const EyeGazeConfig& config() const noexcept { return _config; }

    /// Sets explicit gaze direction in head-local space (+Z forward, +Y up, +X left).
    void setLookDirection(const glm::vec3& headLocalDir) noexcept;
    void clearLookTarget() noexcept { _hasExplicitTarget = false; }

    void update(float deltaSeconds) noexcept;

    [[nodiscard]] float currentPitchRadians() const noexcept { return _currentPitchRad; }
    [[nodiscard]] float currentYawRadians() const noexcept { return _currentYawRad; }
    [[nodiscard]] float lidLookUpWeight() const noexcept;
    [[nodiscard]] float lidLookDownWeight() const noexcept;

private:
    EyeGazeConfig _config;
    bool _hasExplicitTarget = false;
    float _targetPitchRad = 0.0f;
    float _targetYawRad = 0.0f;
    float _currentPitchRad = 0.0f;
    float _currentYawRad = 0.0f;
    float _saccadeTimer = 1.2f;
    std::uint32_t _rngState = 0x87654321u;
};

struct LipSyncConfig {
    float smoothingSpeed = 18.0f;
    float maxJawOpenDegrees = 18.0f;
};

class LipSyncDriver {
public:
    explicit LipSyncDriver(LipSyncConfig config = {}) noexcept;

    void setTargetViseme(Viseme v, float weight) noexcept;
    void setAudioAmplitude(float amplitude01) noexcept;
    void clearTargets() noexcept;

    void update(float deltaSeconds) noexcept;

    [[nodiscard]] float visemeWeight(Viseme v) const noexcept;
    [[nodiscard]] float jawOpenRadians() const noexcept;
    [[nodiscard]] float speechActivity() const noexcept;

private:
    LipSyncConfig _config;
    std::array<float, static_cast<std::size_t>(Viseme::Count)> _targetWeights{};
    std::array<float, static_cast<std::size_t>(Viseme::Count)> _currentWeights{};
};

/// Combines Base (blink + eye lids), Speech (15 Visemes + Jaw), and Mood/Override layers
/// into an AvatarInstance's RuntimeMorphState and facial bones.
class FacialAnimator {
public:
    ProceduralBlink& blink() noexcept { return _blink; }
    const ProceduralBlink& blink() const noexcept { return _blink; }

    EyeGazeController& eyeGaze() noexcept { return _eyeGaze; }
    const EyeGazeController& eyeGaze() const noexcept { return _eyeGaze; }

    LipSyncDriver& lipSync() noexcept { return _lipSync; }
    const LipSyncDriver& lipSync() const noexcept { return _lipSync; }

    void setMoodExpression(std::string_view expressionId, float weight, bool affectedBySpeech = true);
    void clearMoodExpressions() noexcept { _moodExpressions.clear(); }

    /// Advances all facial subsystems and applies layered morph weights + Eye/Jaw bone transforms.
    void update(float deltaSeconds, AvatarInstance& target);

private:
    struct MoodEntry {
        float weight = 0.0f;
        bool affectedBySpeech = true;
    };

    ProceduralBlink _blink;
    EyeGazeController _eyeGaze;
    LipSyncDriver _lipSync;
    std::unordered_map<std::string, MoodEntry> _moodExpressions;
};

} // namespace uvw::runtime::avatar
