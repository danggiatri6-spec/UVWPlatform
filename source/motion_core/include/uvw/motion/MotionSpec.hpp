#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <uvw/avatar/CanonicalBoneTable.generated.hpp>

namespace uvw::motion {

enum class MotionDiagnosticSeverity : std::uint8_t {
    Info = 0,
    Warning = 1,
    Error = 2
};

struct MotionDiagnostic {
    MotionDiagnosticSeverity severity = MotionDiagnosticSeverity::Error;
    std::string code;
    std::string message;
};

struct CanonicalRigRef {
    std::string rigId = "uvw.canonical.humanoid";
    std::string rigVersion = "1.0.0";
};

enum class MotionActionType : std::uint8_t {
    Locomotion = 0,
    Gesture = 1,
    Idle = 2,
    Emote = 3,
    Interaction = 4,
    Custom = 5
};

struct MotionSemantics {
    MotionActionType actionType = MotionActionType::Gesture;
    std::vector<std::string> tags;
    std::vector<std::string> bodyRegions;
    std::string style;
    float speedMultiplier = 1.0f;
    float rhythmBpm = 0.0f;
};

struct MotionLoopSpec {
    bool enabled = false;
    float inPointSeconds = 0.0f;
    float outPointSeconds = 0.0f;
};

struct MotionTimeline {
    float durationSeconds = 0.0f;
    float sampleRateHz = 30.0f;
    MotionLoopSpec loop{};
    float easeInSeconds = 0.0f;
    float easeOutSeconds = 0.0f;
};

enum class RootMotionMode : std::uint8_t {
    None = 0,
    PlanarXZ = 1,
    Full3D = 2
};

struct RootMotionSpec {
    RootMotionMode mode = RootMotionMode::None;
    glm::vec3 totalDisplacementMeters{0.0f, 0.0f, 0.0f};
};

enum class MotionBlendMode : std::uint8_t {
    Override = 0,
    Additive = 1
};

enum class MotionInterpolation : std::uint8_t {
    Step = 0,
    Linear = 1,
    CubicHermite = 2
};

struct MotionKeyframeSpec {
    float time = 0.0f;
    std::optional<glm::quat> rotationWxyz;
    std::optional<glm::vec3> translationMeters;
    std::optional<glm::vec3> scale;
    MotionInterpolation interpolation = MotionInterpolation::Linear;
};

struct MotionTrackSpec {
    std::string boneName;
    uvw::avatar::BoneID resolvedBoneId = uvw::avatar::kInvalidBoneID;
    std::uint8_t priority = 2;
    MotionBlendMode blendMode = MotionBlendMode::Override;
    std::vector<MotionKeyframeSpec> keyframes;
};

struct FootContactConstraint {
    std::string boneName;
    float startTime = 0.0f;
    float endTime = 0.0f;
    bool lockPosition = true;
};

struct BodyContactConstraint {
    std::string boneName;
    std::string targetLabel;
    float startTime = 0.0f;
    float endTime = 0.0f;
};

struct MotionConstraintsSpec {
    std::vector<FootContactConstraint> footContacts;
    std::vector<BodyContactConstraint> bodyContacts;
};

struct PartialEditSpec {
    std::vector<std::string> lockedBones;
    bool hasEditableTimeRange = false;
    float editableStartTime = 0.0f;
    float editableEndTime = 0.0f;
};

enum class MotionSourceType : std::uint8_t {
    AiGenerated = 0,
    BvhImport = 1,
    SlAnim = 2,
    Mpfb2 = 3,
    FbxImport = 4,
    Authored = 5
};

struct AiModelMetadata {
    std::string provider;
    std::string modelId;
    std::string prompt;
    std::optional<std::int64_t> seed;
};

struct MotionProvenance {
    MotionSourceType sourceType = MotionSourceType::Authored;
    std::string license;
    std::string author;
    std::optional<AiModelMetadata> aiModel;
};

struct MotionSpec {
    std::string specVersion = "1.0.0";
    std::string motionId;
    CanonicalRigRef canonicalRigRef{};
    MotionSemantics semantics{};
    MotionTimeline timeline{};
    RootMotionSpec rootMotion{};
    std::vector<MotionTrackSpec> tracks;
    MotionConstraintsSpec constraints{};
    PartialEditSpec partialEdit{};
    MotionProvenance provenance{};
};

struct MotionSpecValidationResult {
    bool valid = false;
    std::vector<MotionDiagnostic> diagnostics;
};

struct MotionSpecParseResult {
    bool success = false;
    MotionSpec spec;
    std::vector<MotionDiagnostic> diagnostics;
};

[[nodiscard]] MotionSpecValidationResult validateMotionSpec(MotionSpec& spec);
[[nodiscard]] MotionSpecParseResult parseMotionSpecJson(std::string_view jsonText);
[[nodiscard]] std::string serializeMotionSpecJson(const MotionSpec& spec);

} // namespace uvw::motion
