#include "uvw/runtime/avatar/FacialAnimator.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/quaternion.hpp>

#include <uvw/avatar/CanonicalBoneTable.generated.hpp>

namespace uvw::runtime::avatar {

namespace {

float nextRandom01(std::uint32_t& state) noexcept {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<float>(state & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float expApproach(float current, float target, float speed, float dt) noexcept {
    if (dt <= 0.0f) {
        return current;
    }
    const float alpha = 1.0f - std::exp(-speed * dt);
    return current + (target - current) * alpha;
}

} // namespace

ProceduralBlink::ProceduralBlink(ProceduralBlinkConfig config) noexcept
    : _config(std::move(config)) {
    _timeUntilNextBlink = 0.5f * (_config.minIntervalSeconds + _config.maxIntervalSeconds);
}

void ProceduralBlink::triggerBlink() noexcept {
    _blinking = true;
    _blinkElapsed = 0.0f;
}

void ProceduralBlink::update(float deltaSeconds) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f) {
        return;
    }

    if (!_blinking) {
        _timeUntilNextBlink -= deltaSeconds;
        _weight = 0.0f;
        if (_timeUntilNextBlink <= 0.0f) {
            triggerBlink();
        }
        return;
    }

    _blinkElapsed += deltaSeconds;
    const float dur = std::max(_config.blinkDurationSeconds, 0.02f);
    if (_blinkElapsed >= dur) {
        _blinking = false;
        _blinkElapsed = 0.0f;
        _weight = 0.0f;
        const float r = nextRandom01(_rngState);
        _timeUntilNextBlink = _config.minIntervalSeconds +
            r * std::max(0.0f, _config.maxIntervalSeconds - _config.minIntervalSeconds);
        return;
    }

    // Fast close (first 35%), smooth open (remaining 65%).
    const float u = _blinkElapsed / dur;
    if (u < 0.35f) {
        _weight = std::sin((u / 0.35f) * glm::half_pi<float>());
    } else {
        const float openU = (u - 0.35f) / 0.65f;
        _weight = std::cos(openU * glm::half_pi<float>());
    }
    _weight = std::clamp(_weight, 0.0f, 1.0f);
}

EyeGazeController::EyeGazeController(EyeGazeConfig config) noexcept
    : _config(std::move(config)) {}

void EyeGazeController::setLookDirection(const glm::vec3& headLocalDir) noexcept {
    const float len = glm::length(headLocalDir);
    if (len <= 1e-5f || !std::isfinite(len)) {
        return;
    }
    const glm::vec3 d = headLocalDir / len;
    const float rawYaw = std::atan2(d.x, std::max(d.z, 1e-4f));
    const float rawPitch = std::asin(std::clamp(d.y, -1.0f, 1.0f));

    const float maxPitch = glm::radians(_config.maxPitchDegrees);
    const float maxYaw = glm::radians(_config.maxYawDegrees);
    _targetPitchRad = std::clamp(rawPitch, -maxPitch, maxPitch);
    _targetYawRad = std::clamp(rawYaw, -maxYaw, maxYaw);
    _hasExplicitTarget = true;
}

void EyeGazeController::update(float deltaSeconds) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f) {
        return;
    }

    if (!_hasExplicitTarget) {
        _saccadeTimer -= deltaSeconds;
        if (_saccadeTimer <= 0.0f) {
            const float maxSac = glm::radians(_config.maxSaccadeDegrees);
            _targetYawRad = (nextRandom01(_rngState) * 2.0f - 1.0f) * maxSac;
            _targetPitchRad = (nextRandom01(_rngState) * 2.0f - 1.0f) * (maxSac * 0.6f);
            const float r = nextRandom01(_rngState);
            _saccadeTimer = _config.minSaccadeIntervalSeconds +
                r * std::max(0.0f, _config.maxSaccadeIntervalSeconds - _config.minSaccadeIntervalSeconds);
        }
    }

    _currentPitchRad = expApproach(_currentPitchRad, _targetPitchRad, _config.smoothingSpeed, deltaSeconds);
    _currentYawRad = expApproach(_currentYawRad, _targetYawRad, _config.smoothingSpeed, deltaSeconds);
}

float EyeGazeController::lidLookUpWeight() const noexcept {
    const float maxPitch = glm::radians(std::max(_config.maxPitchDegrees, 1.0f));
    return (_currentPitchRad > 0.0f) ? std::clamp(_currentPitchRad / maxPitch, 0.0f, 1.0f) : 0.0f;
}

float EyeGazeController::lidLookDownWeight() const noexcept {
    const float maxPitch = glm::radians(std::max(_config.maxPitchDegrees, 1.0f));
    return (_currentPitchRad < 0.0f) ? std::clamp(-_currentPitchRad / maxPitch, 0.0f, 1.0f) : 0.0f;
}

LipSyncDriver::LipSyncDriver(LipSyncConfig config) noexcept
    : _config(config) {
    _targetWeights[0] = 1.0f;
    _currentWeights[0] = 1.0f;
}

void LipSyncDriver::setTargetViseme(Viseme v, float weight) noexcept {
    const auto idx = static_cast<std::size_t>(v);
    if (idx < _targetWeights.size() && std::isfinite(weight)) {
        _targetWeights[idx] = std::clamp(weight, 0.0f, 1.0f);
    }
}

void LipSyncDriver::setAudioAmplitude(float amplitude01) noexcept {
    if (!std::isfinite(amplitude01)) {
        return;
    }
    const float a = std::clamp(amplitude01, 0.0f, 1.0f);
    clearTargets();
    if (a < 0.05f) {
        _targetWeights[static_cast<std::size_t>(Viseme::Sil)] = 1.0f;
    } else if (a < 0.4f) {
        _targetWeights[static_cast<std::size_t>(Viseme::E)] = a / 0.4f;
    } else {
        _targetWeights[static_cast<std::size_t>(Viseme::Aa)] = a;
    }
}

void LipSyncDriver::clearTargets() noexcept {
    _targetWeights.fill(0.0f);
}

void LipSyncDriver::update(float deltaSeconds) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f) {
        return;
    }
    for (std::size_t i = 0; i < _currentWeights.size(); ++i) {
        _currentWeights[i] = expApproach(_currentWeights[i], _targetWeights[i], _config.smoothingSpeed, deltaSeconds);
    }
}

float LipSyncDriver::visemeWeight(Viseme v) const noexcept {
    const auto idx = static_cast<std::size_t>(v);
    return (idx < _currentWeights.size()) ? _currentWeights[idx] : 0.0f;
}

float LipSyncDriver::jawOpenRadians() const noexcept {
    const float openFactor = std::clamp(
        0.9f * visemeWeight(Viseme::Aa) +
        0.7f * visemeWeight(Viseme::Oh) +
        0.55f * visemeWeight(Viseme::E) +
        0.45f * visemeWeight(Viseme::Ou),
        0.0f,
        1.0f);
    return openFactor * glm::radians(_config.maxJawOpenDegrees);
}

float LipSyncDriver::speechActivity() const noexcept {
    float maxNonSil = 0.0f;
    for (std::size_t i = 1; i < _currentWeights.size(); ++i) {
        maxNonSil = std::max(maxNonSil, _currentWeights[i]);
    }
    return std::clamp(maxNonSil, 0.0f, 1.0f);
}

void FacialAnimator::setMoodExpression(std::string_view expressionId, float weight, bool affectedBySpeech) {
    if (expressionId.empty() || !std::isfinite(weight)) {
        return;
    }
    _moodExpressions[std::string(expressionId)] = MoodEntry{std::clamp(weight, 0.0f, 1.0f), affectedBySpeech};
}

void FacialAnimator::update(float deltaSeconds, AvatarInstance& target) {
    _blink.update(deltaSeconds);
    _eyeGaze.update(deltaSeconds);
    _lipSync.update(deltaSeconds);

    if (!target.isReady()) {
        return;
    }

    if (target.canShowExpressionUI()) {
        auto& morph = target.morphState();
        const float speech = _lipSync.speechActivity();

        // Layer 1: Base (blink + eyelid follow)
        morph.setExpressionWeight(_blink.config().blinkLeftExpressionId, _blink.currentWeight());
        morph.setExpressionWeight(_blink.config().blinkRightExpressionId, _blink.currentWeight());
        morph.setExpressionWeight(_eyeGaze.config().lidUpExpressionId, _eyeGaze.lidLookUpWeight());
        morph.setExpressionWeight(_eyeGaze.config().lidDownExpressionId, _eyeGaze.lidLookDownWeight());

        // Layer 3: Mood/Override (attenuated on mouth-conflicting expressions while speaking)
        for (const auto& [exprId, entry] : _moodExpressions) {
            const float scale = entry.affectedBySpeech ? (1.0f - 0.7f * speech) : 1.0f;
            morph.setExpressionWeight(exprId, entry.weight * scale);
        }

        // Layer 2: Speech (15 Visemes)
        for (std::uint8_t i = 0; i < static_cast<std::uint8_t>(Viseme::Count); ++i) {
            const auto v = static_cast<Viseme>(i);
            morph.setExpressionWeight(visemeExpressionName(v), _lipSync.visemeWeight(v));
        }
    }

    if (target.canUseAnimation()) {
        auto& pose = target.poseState();
        bool poseDirty = false;

        const glm::quat eyeRot =
            glm::angleAxis(_eyeGaze.currentYawRadians(), glm::vec3{0.0f, 1.0f, 0.0f}) *
            glm::angleAxis(-_eyeGaze.currentPitchRadians(), glm::vec3{1.0f, 0.0f, 0.0f});

        if (const auto lEye = pose.findJoint(uvw::avatar::CanonicalBones::LeftEye);
            lEye != uvw::avatar::kInvalidJointIndex) {
            auto tx = pose.localTransform(lEye);
            tx.rotation = eyeRot;
            pose.setLocalTransform(lEye, tx);
            poseDirty = true;
        }
        if (const auto rEye = pose.findJoint(uvw::avatar::CanonicalBones::RightEye);
            rEye != uvw::avatar::kInvalidJointIndex) {
            auto tx = pose.localTransform(rEye);
            tx.rotation = eyeRot;
            pose.setLocalTransform(rEye, tx);
            poseDirty = true;
        }
        if (const auto jaw = pose.findJoint(uvw::avatar::CanonicalBones::Jaw);
            jaw != uvw::avatar::kInvalidJointIndex) {
            auto tx = pose.localTransform(jaw);
            tx.rotation = glm::angleAxis(_lipSync.jawOpenRadians(), glm::vec3{1.0f, 0.0f, 0.0f});
            pose.setLocalTransform(jaw, tx);
            poseDirty = true;
        }

        if (poseDirty) {
            pose.evaluateModelPose();
            pose.computeSkinMatrices();
        }
    }
}

} // namespace uvw::runtime::avatar
