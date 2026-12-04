#include <algorithm>
#include <string>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include <uvw/import/BvhAnimationImporter.hpp>
#include <uvw/import/AnimationRetargeter.hpp>
#include <uvw/import/CanonicalBoneMapper.hpp>
#include <uvw/avatar/CanonicalBoneTable.generated.hpp>

using namespace uvw::import;
using namespace uvw::avatar;

TEST_CASE("BVH importer decodes canonical humanoid tracks and ordered Euler channels", "[import][bvh]") {
    const std::string bvh = R"(HIERARCHY
ROOT Hips {
 OFFSET 0 100 0
 CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation
 JOINT Spine {
  OFFSET 0 15 0
  CHANNELS 3 Zrotation Xrotation Yrotation
  JOINT Head {
   OFFSET 0 20 0
   CHANNELS 3 Zrotation Xrotation Yrotation
   End Site { OFFSET 0 10 0 }
  }
 }
}
MOTION
Frames: 2
Frame Time: 0.5
0 100 0 0 0 0  0 0 0  0 0 0
10 100 0 90 0 0  0 0 0  0 0 0
)";
    BvhAnimationImporter importer;
    const auto result = importer.importFromText(bvh);
    REQUIRE(result.success);
    REQUIRE(result.animations.size() == 1);
    const auto& clip = result.animations.front();
    REQUIRE(clip.tracks.size() == 3);
    REQUIRE(clip.durationSeconds == Catch::Approx(0.5f));
    REQUIRE(result.sourceSkeleton.size() == 3);
    REQUIRE(result.sourceSkeleton[0].parentIndex == -1);
    REQUIRE(result.sourceSkeleton[1].parentIndex == 0);
    REQUIRE(result.sourceSkeleton[2].parentIndex == 1);
    REQUIRE(result.sourceSkeleton[0].offsetMeters.y == Catch::Approx(1.0f));
    REQUIRE(result.frameCount == 2);
    REQUIRE(result.frameTimeSeconds == Catch::Approx(0.5f));

    const auto hips = std::find_if(clip.tracks.begin(), clip.tracks.end(), [](const auto& t) {
        return t.targetBoneId == CanonicalBones::Hips;
    });
    REQUIRE(hips != clip.tracks.end());
    REQUIRE(hips->translations.size() == 2);
    REQUIRE(hips->rotations.size() == 2);
    REQUIRE(hips->translations[0].value.y == Catch::Approx(1.0f));
    REQUIRE(hips->translations[1].value.x == Catch::Approx(0.1f));
    REQUIRE(hips->rotations[1].value.z == Catch::Approx(std::sqrt(0.5f)).margin(1e-4f));
    REQUIRE(validateAnimationClip(clip));
}

TEST_CASE("BVH importer supports common Mixamo aliases and configurable translation units", "[import][bvh]") {
    const std::string bvh = R"(HIERARCHY
ROOT mixamorig:Hips {
 OFFSET 0 0 0
 CHANNELS 3 Xposition Yposition Zposition
 JOINT mixamorig:LeftArm {
  OFFSET 10 0 0
  CHANNELS 1 Zrotation
 }
}
MOTION
Frames: 2
Frame Time: 0.0333333
0 0 0 0
100 0 0 45
)";
    BvhAnimationImporter importer;
    BvhImportOptions options;
    options.translationScaleToMeters = 0.001f;
    const auto result = importer.importFromText(bvh, options);
    REQUIRE(result.success);
    REQUIRE(result.animations.front().tracks.size() == 2);
    const auto& hips = result.animations.front().tracks[0];
    REQUIRE(hips.targetBoneId == CanonicalBones::Hips);
    REQUIRE(hips.translations[1].value.x == Catch::Approx(0.1f));
    const auto& arm = result.animations.front().tracks[1];
    REQUIRE(arm.targetBoneId == CanonicalBones::LeftUpperArm);
    REQUIRE(arm.rotations[1].value.z == Catch::Approx(std::sin(glm::radians(45.0f) * 0.5f)).margin(1e-4f));
}

TEST_CASE("BVH importer rejects truncated motion and malformed hierarchy", "[import][bvh]") {
    BvhAnimationImporter importer;
    const auto truncated = importer.importFromText(R"(HIERARCHY
ROOT Hips { OFFSET 0 0 0 CHANNELS 3 Xposition Yposition Zposition }
MOTION
Frames: 2
Frame Time: 0.1
0 0 0
)");
    REQUIRE_FALSE(truncated.success);
    REQUIRE_FALSE(truncated.diagnostics.empty());

    const auto malformed = importer.importFromText("HIERARCHY ROOT Hips { OFFSET 0 0 0 CHANNELS 1 Xrotation");
    REQUIRE_FALSE(malformed.success);
}

TEST_CASE("BVH importer warns and skips non-canonical joints without corrupting mapped clips", "[import][bvh]") {
    const std::string bvh = R"(HIERARCHY
ROOT Hips {
 OFFSET 0 0 0
 CHANNELS 3 Xposition Yposition Zposition
 JOINT Helper {
  OFFSET 0 1 0
  CHANNELS 1 Zrotation
 }
}
MOTION
Frames: 2
Frame Time: 0.1
0 0 0 0 0
1 0 0 30
)";
    BvhAnimationImporter importer;
    const auto result = importer.importFromText(bvh);
    REQUIRE(result.success);
    REQUIRE(result.animations.front().tracks.size() == 1);
    REQUIRE(std::any_of(result.diagnostics.begin(), result.diagnostics.end(), [](const auto& d) {
        return d.code == "BVH-UNMAPPED-BONE";
    }));
}

TEST_CASE("Canonical mapper supports explicit CMU aliases and manual overrides", "[import][mapping]") {
    CanonicalBoneMappingOptions options;
    options.sourceRig = SourceRigProfile::CMU;
    REQUIRE(CanonicalBoneMapper::map("mixamorig:Hips").boneId == CanonicalBones::Hips);
    REQUIRE(CanonicalBoneMapper::map("LeftUpperArm").kind == BoneMappingKind::CanonicalExact);
    REQUIRE(CanonicalBoneMapper::map("lHumerus", options).boneId == CanonicalBones::LeftUpperArm);
    REQUIRE(CanonicalBoneMapper::map("unrecognized_left_arm", options).boneId == kInvalidBoneID);
    options.sourceRig = SourceRigProfile::MPFB2;
    REQUIRE(CanonicalBoneMapper::map("thumb.01.L", options).boneId == CanonicalBones::LeftThumbProximal);
    REQUIRE(CanonicalBoneMapper::map("pinky.03.R", options).boneId == CanonicalBones::RightLittleDistal);
    REQUIRE(CanonicalBoneMapper::map("ball.L", options).boneId == CanonicalBones::LeftToes);
    options.sourceRig = SourceRigProfile::CMU;
    options.manualOverrides.emplace("customleftarm", CanonicalBones::LeftUpperArm);
    const auto mapped = CanonicalBoneMapper::map("custom-left-arm", options);
    REQUIRE(mapped.kind == BoneMappingKind::ManualOverride);
    REQUIRE(mapped.boneId == CanonicalBones::LeftUpperArm);
}

TEST_CASE("BVH importer uses the selected CMU mapping profile", "[import][bvh][mapping]") {
    const std::string bvh = R"(HIERARCHY
ROOT Hips {
 OFFSET 0 0 0
 CHANNELS 3 Xposition Yposition Zposition
 JOINT lHumerus {
  OFFSET 25 0 0
  CHANNELS 1 Zrotation
 }
}
MOTION
Frames: 2
Frame Time: 0.1
0 0 0 0
10 0 0 30
)";
    BvhImportOptions options;
    options.boneMapping.sourceRig = SourceRigProfile::CMU;
    const auto result = BvhAnimationImporter{}.importFromText(bvh, options);
    REQUIRE(result.success);
    REQUIRE(result.animations.front().tracks.size() == 2);
    REQUIRE(result.animations.front().tracks.back().targetBoneId == CanonicalBones::LeftUpperArm);
}

TEST_CASE("BVH importer preserves explicit per-joint axis calibration in source profile", "[import][bvh][retarget]") {
    const std::string bvh = R"(HIERARCHY
ROOT Hips {
 OFFSET 0 0 0
 CHANNELS 3 Xposition Yposition Zposition
 JOINT lHumerus {
  OFFSET 25 0 0
  CHANNELS 1 Zrotation
 }
}
MOTION
Frames: 1
Frame Time: 0.1
0 0 0 0
)";
    BvhImportOptions options;
    options.boneMapping.sourceRig = SourceRigProfile::CMU;
    const glm::quat correction = glm::angleAxis(glm::half_pi<float>(), glm::vec3{0, 0, 1});
    options.sourceToCanonicalAxisCorrections.emplace("lhumerus", correction);
    const auto result = BvhAnimationImporter{}.importFromText(bvh, options);
    REQUIRE(result.success);
    REQUIRE(result.sourceSkeleton.size() == 2);
    REQUIRE(result.sourceSkeleton[1].canonicalBoneId == CanonicalBones::LeftUpperArm);
    REQUIRE(result.sourceSkeleton[1].hasExplicitAxisCorrection);
    REQUIRE(std::abs(glm::dot(result.sourceSkeleton[1].sourceToCanonicalRotation, correction)) ==
            Catch::Approx(1.0f).margin(1e-5f));
    const auto profile = makeBvhSkeletonProfile(result.sourceSkeleton);
    REQUIRE(profile.validate());
    REQUIRE(profile.joints[1].hasExplicitAxisCorrection);
    REQUIRE(std::abs(glm::dot(profile.joints[1].sourceToCanonicalRotation, correction)) ==
            Catch::Approx(1.0f).margin(1e-5f));
}

TEST_CASE("BVH importer composes animation deltas on calibrated source rest rotations", "[import][bvh][retarget]") {
    const std::string bvh = R"(HIERARCHY
ROOT Hips {
 OFFSET 0 0 0
 CHANNELS 1 Zrotation
}
MOTION
Frames: 2
Frame Time: 0.1
0
30
)";
    BvhImportOptions options;
    const glm::quat rest = glm::angleAxis(glm::radians(90.0f), glm::vec3{0, 0, 1});
    options.restLocalRotations.emplace("hips", rest);
    const auto imported = BvhAnimationImporter{}.importFromText(bvh, options);
    REQUIRE(imported.success);
    REQUIRE(imported.sourceSkeleton.front().hasExplicitRestRotation);
    const auto profile = makeBvhSkeletonProfile(imported.sourceSkeleton);
    REQUIRE(profile.validate());
    REQUIRE(profile.sourceFormat == SourceSkeletonFormat::Bvh);
    REQUIRE(profile.coordinateSystem == SourceCoordinateSystem::BvhUnspecified);
    REQUIRE(profile.translationUnitToMeters == Catch::Approx(1.0f));
    REQUIRE(profile.joints.front().sourceIndex == 0);
    REQUIRE(profile.joints.front().hasRestModel);
    REQUIRE(profile.joints.front().hasExplicitRestRotation);
    const glm::quat expected = glm::angleAxis(glm::radians(120.0f), glm::vec3{0, 0, 1});
    const glm::quat actual = imported.animations.front().tracks.front().rotations.back().value;
    REQUIRE(std::abs(glm::dot(glm::normalize(actual), expected)) ==
            Catch::Approx(1.0f).margin(1e-5f));
    REQUIRE(std::abs(glm::dot(profile.joints.front().restLocal.rotation, rest)) ==
            Catch::Approx(1.0f).margin(1e-5f));
}
