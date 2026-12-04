#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <string>

#include <uvw/motion/MotionSpec.hpp>

using namespace uvw::motion;

namespace {

const char* kValidMotionSpecJson = R"({
  "specVersion": "1.0.0",
  "motionId": "wave_walk_001",
  "canonicalRigRef": { "rigId": "uvw.canonical.humanoid", "rigVersion": "1.0.0" },
  "semantics": {
    "actionType": "gesture",
    "bodyRegions": ["RightArm", "Spine"],
    "style": "friendly_casual",
    "speedMultiplier": 1.0,
    "rhythmBpm": 110.0
  },
  "timeline": {
    "durationSeconds": 1.5,
    "loop": { "enabled": true, "inPointSeconds": 0.2, "outPointSeconds": 1.3 },
    "easeInSeconds": 0.2,
    "easeOutSeconds": 0.25
  },
  "rootMotion": { "mode": "none", "totalDisplacementMeters": [0.0, 0.0, 0.0] },
  "tracks": [
    {
      "boneName": "RightUpperArm",
      "priority": 4,
      "blendMode": "override",
      "keyframes": [
        { "time": 0.0, "rotationWxyz": [1.0, 0.0, 0.0, 0.0], "interpolation": "linear" },
        { "time": 0.5, "rotationWxyz": [0.866, 0.0, 0.0, -0.5], "interpolation": "linear" },
        { "time": 1.5, "rotationWxyz": [1.0, 0.0, 0.0, 0.0], "interpolation": "linear" }
      ]
    }
  ],
  "constraints": {
    "footContacts": [
      { "boneName": "LeftFoot", "startTime": 0.0, "endTime": 1.5, "lockPosition": true }
    ]
  },
  "partialEdit": {
    "lockedBones": ["Hips", "LeftUpperLeg"],
    "editableTimeRange": [0.2, 1.3]
  },
  "provenance": {
    "sourceType": "ai_generated",
    "license": "CC0-1.0",
    "aiModel": { "provider": "external_diffusion", "modelId": "motion-v1", "prompt": "friendly wave", "seed": 42 }
  }
})";

} // namespace

TEST_CASE("MotionSpec parses valid JSON, resolves Canonical BoneID, and round-trips", "[motion][c1]") {
    auto res = parseMotionSpecJson(kValidMotionSpecJson);
    REQUIRE(res.success);
    REQUIRE(res.spec.motionId == "wave_walk_001");
    REQUIRE(res.spec.tracks.size() == 1);
    REQUIRE(res.spec.tracks[0].resolvedBoneId == uvw::avatar::CanonicalBones::RightUpperArm);
    REQUIRE(res.spec.tracks[0].priority == 4);
    REQUIRE(res.spec.timeline.loop.enabled);
    REQUIRE(res.spec.provenance.aiModel.has_value());
    REQUIRE(res.spec.provenance.aiModel->seed == 42);

    const std::string serialized = serializeMotionSpecJson(res.spec);
    auto roundTrip = parseMotionSpecJson(serialized);
    REQUIRE(roundTrip.success);
    REQUIRE(roundTrip.spec.motionId == res.spec.motionId);
    REQUIRE(roundTrip.spec.tracks[0].resolvedBoneId == res.spec.tracks[0].resolvedBoneId);
    REQUIRE(roundTrip.spec.tracks[0].keyframes.size() == 3);
}

TEST_CASE("MotionSpec rejects unknown bones, duplicate tracks, missing license, and bad timelines", "[motion][c1][validation]") {
    auto base = parseMotionSpecJson(kValidMotionSpecJson);
    REQUIRE(base.success);

    SECTION("Unknown bone rejected") {
        MotionSpec s = base.spec;
        s.tracks[0].boneName = "NonExistentBone";
        auto v = validateMotionSpec(s);
        REQUIRE_FALSE(v.valid);
    }

    SECTION("Duplicate canonical bone track rejected") {
        MotionSpec s = base.spec;
        s.tracks.push_back(s.tracks[0]);
        auto v = validateMotionSpec(s);
        REQUIRE_FALSE(v.valid);
    }

    SECTION("Missing license rejected") {
        MotionSpec s = base.spec;
        s.provenance.license.clear();
        auto v = validateMotionSpec(s);
        REQUIRE_FALSE(v.valid);
    }

    SECTION("Invalid loop bounds rejected") {
        MotionSpec s = base.spec;
        s.timeline.loop.inPointSeconds = 1.4f;
        s.timeline.loop.outPointSeconds = 1.0f;
        auto v = validateMotionSpec(s);
        REQUIRE_FALSE(v.valid);
    }

    SECTION("Ease exceeding duration emits warning but remains valid") {
        MotionSpec s = base.spec;
        s.timeline.easeInSeconds = 1.0f;
        s.timeline.easeOutSeconds = 1.0f;
        auto v = validateMotionSpec(s);
        REQUIRE(v.valid);
        REQUIRE_FALSE(v.diagnostics.empty());
        REQUIRE(v.diagnostics[0].code == "MOT-SPEC-EASE-CLAMPED");
    }

    SECTION("Zero quaternion and non-increasing keyframe time rejected") {
        MotionSpec s = base.spec;
        s.tracks[0].keyframes[1].rotationWxyz = glm::quat(0, 0, 0, 0);
        REQUIRE_FALSE(validateMotionSpec(s).valid);

        s = base.spec;
        s.tracks[0].keyframes[1].time = 0.0f;
        REQUIRE_FALSE(validateMotionSpec(s).valid);
    }

    SECTION("Priority above 7 rejected") {
        MotionSpec s = base.spec;
        s.tracks[0].priority = 8;
        REQUIRE_FALSE(validateMotionSpec(s).valid);
    }
}
