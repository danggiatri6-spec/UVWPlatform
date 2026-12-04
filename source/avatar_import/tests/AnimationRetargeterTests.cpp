#include <cmath>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <uvw/import/AnimationRetargeter.hpp>
#include <uvw/avatar/CanonicalBoneTable.generated.hpp>
using namespace uvw::import;
using namespace uvw::avatar;
namespace {
uvw::asset::AvatarAsset makeTargetAvatar() {
    uvw::asset::AvatarAsset target;
    const auto joint = target.deformSkeleton.addJoint("Hips", kInvalidJointIndex,
        Transform{glm::vec3(0, 1, 0), glm::angleAxis(glm::half_pi<float>(), glm::vec3(1, 0, 0)), glm::vec3(1)});
    REQUIRE(joint == 0);
    REQUIRE(target.bindPose.buildFromSkeleton(target.deformSkeleton));
    REQUIRE(target.canonicalRig.bind(CanonicalBones::Hips, joint));
    return target;
}
}
TEST_CASE("BVH hierarchy metadata adapts to a generic skeleton profile", "[import][retarget]") {
    BvhSourceJoint hips;
    hips.name = "Hips";
    hips.parentIndex = -1;
    hips.offsetMeters = glm::vec3(0, 0.9f, 0);
    hips.canonicalBoneId = CanonicalBones::Hips;
    const auto profile = makeBvhSkeletonProfile({hips});
    REQUIRE(profile.validate());
    REQUIRE(profile.joints.front().restLocal.translation.y == Catch::Approx(0.9f));
}
TEST_CASE("Animation retargeter composes source delta onto target bind orientation", "[import][retarget]") {
    SkeletonProfile source;
    SkeletonProfileJoint hips;
    hips.name = "Hips";
    hips.canonicalBoneId = CanonicalBones::Hips;
    source.joints.push_back(hips);
    uvw::runtime::avatar::AnimationClip clip;
    clip.clipId = "turn";
    clip.displayName = "Turn";
    clip.durationSeconds = 1.0f;
    uvw::runtime::avatar::BoneTrack track;
    track.targetBoneId = CanonicalBones::Hips;
    track.rotations = {{0.0f, glm::quat(1, 0, 0, 0)},
                       {1.0f, glm::angleAxis(glm::half_pi<float>(), glm::vec3(0, 0, 1))}};
    track.translations = {{0.0f, glm::vec3(4, 0, 0)}, {1.0f, glm::vec3(5, 0, 0)}};
    clip.tracks.push_back(track);
    const auto target = makeTargetAvatar();
    const auto result = AnimationRetargeter{}.retarget(clip, source, target);
    REQUIRE(result.success);
    REQUIRE(result.animation.tracks.size() == 1);
    const auto& output = result.animation.tracks.front();
    const glm::quat expected = glm::normalize(
        glm::angleAxis(glm::half_pi<float>(), glm::vec3(0, 0, 1)) *
        target.bindPose.localTransform(0).rotation);
    REQUIRE(std::abs(glm::dot(output.rotations.back().value, expected)) == Catch::Approx(1.0f).margin(1.0e-4f));
    REQUIRE(output.translations.front().value.x == Catch::Approx(0.0f));
    REQUIRE(output.translations.back().value.x == Catch::Approx(1.0f));
    REQUIRE(output.translations.back().value.y == Catch::Approx(1.0f));
}
TEST_CASE("Animation retargeter rejects ambiguous source BoneID mappings", "[import][retarget]") {
    SkeletonProfile source;
    SkeletonProfileJoint first;
    first.name = "Hips";
    first.canonicalBoneId = CanonicalBones::Hips;
    source.joints.push_back(first);
    SkeletonProfileJoint duplicate = first;
    duplicate.name = "Pelvis";
    duplicate.parentIndex = 0;
    source.joints.push_back(duplicate);
    uvw::runtime::avatar::AnimationClip clip;
    clip.durationSeconds = 1.0f;
    uvw::runtime::avatar::BoneTrack track;
    track.targetBoneId = CanonicalBones::Hips;
    track.rotations.push_back({0.0f, glm::quat(1, 0, 0, 0)});
    clip.tracks.push_back(track);
    const auto target = makeTargetAvatar();
    const auto result = AnimationRetargeter{}.retarget(clip, source, target);
    REQUIRE_FALSE(result.success);
    REQUIRE_FALSE(result.diagnostics.empty());
}


TEST_CASE("BVH importer profile adapter retargets motion onto target bind pose", "[import][retarget][bvh]") {
    const std::string bvh = R"(HIERARCHY
ROOT Hips {
 OFFSET 0 0 0
 CHANNELS 6 Xposition Yposition Zposition Zrotation Xrotation Yrotation
 JOINT LeftArm {
  OFFSET 25 0 0
  CHANNELS 3 Zrotation Xrotation Yrotation
 }
}
MOTION
Frames: 2
Frame Time: 0.1
0 0 0 0 0 0  0 0 0
10 0 0 0 0 0  0 0 0
)";
    const auto imported = BvhAnimationImporter{}.importFromText(bvh);
    REQUIRE(imported.success);
    REQUIRE(imported.sourceSkeleton.size() == 2);

    const auto sourceProfile = makeBvhSkeletonProfile(imported.sourceSkeleton);
    REQUIRE(sourceProfile.validate());

    const auto target = makeTargetAvatar();
    const auto result = AnimationRetargeter{}.retarget(
        imported.animations.front(), sourceProfile, target);
    REQUIRE(result.success);
    REQUIRE(result.animation.tracks.size() == 1);
    REQUIRE_FALSE(result.diagnostics.empty()); // LeftUpperArm is absent on this target rig.

    const auto& hips = result.animation.tracks.front();
    REQUIRE(hips.targetBoneId == CanonicalBones::Hips);
    REQUIRE(hips.translations.size() == 2);
    REQUIRE(hips.translations[0].value.x == Catch::Approx(0.0f));
    REQUIRE(hips.translations[0].value.y == Catch::Approx(1.0f));
    REQUIRE(hips.translations[1].value.x == Catch::Approx(0.1f));
    REQUIRE(hips.translations[1].value.y == Catch::Approx(1.0f));
}

TEST_CASE("Retargeter folds static intermediary helper rest transforms into canonical tracks", "[import][retarget][helpers]") {
    SkeletonProfile source;
    SkeletonProfileJoint helper;
    helper.name = "HeadTwistHelper";
    helper.parentIndex = -1;
    helper.restLocal.rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0, 0, 1));
    helper.hasRestModel = true;
    helper.restModel = helper.restLocal;
    helper.isHelper = true;
    helper.hasDeformationRole = true;
    source.joints.push_back(helper);

    SkeletonProfileJoint hips;
    hips.name = "Hips";
    hips.parentIndex = 0;
    hips.canonicalBoneId = CanonicalBones::Hips;
    hips.restLocal.translation = glm::vec3(0, 1, 0);
    hips.restModel = Transform::compose(helper.restModel, hips.restLocal);
    hips.hasRestModel = true;
    hips.segmentLengthMeters = 1.0f;
    source.joints.push_back(hips);
    REQUIRE(source.validate());

    uvw::runtime::avatar::AnimationClip clip;
    clip.clipId = "helper-fold";
    clip.displayName = "Helper Fold";
    clip.durationSeconds = 1.0f;
    uvw::runtime::avatar::BoneTrack track;
    track.targetBoneId = CanonicalBones::Hips;
    track.rotations = {
        {0.0f, glm::quat(1, 0, 0, 0)},
        {1.0f, glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(1, 0, 0))}
    };
    clip.tracks.push_back(track);

    const auto target = makeTargetAvatar();
    const auto result = AnimationRetargeter{}.retarget(clip, source, target);
    REQUIRE(result.success);
    REQUIRE(result.animation.tracks.size() == 1);
    const auto& output = result.animation.tracks.front();
    const glm::quat targetRest = target.bindPose.localTransform(0).rotation;
    REQUIRE(std::abs(glm::dot(output.rotations.front().value, targetRest)) ==
        Catch::Approx(1.0f).margin(1.0e-4f));
    const glm::quat expected = glm::normalize(
        glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0, 1, 0)) * targetRest);
    REQUIRE(std::abs(glm::dot(output.rotations.back().value, expected)) ==
        Catch::Approx(1.0f).margin(1.0e-4f));
}

TEST_CASE("RootMotionOnly extracts root translation into a separate target-model-space track", "[import][retarget][root_motion]") {
    SkeletonProfile source;
    SkeletonProfileJoint hips;
    hips.name = "Hips";
    hips.canonicalBoneId = CanonicalBones::Hips;
    source.joints.push_back(hips);
    REQUIRE(source.validate());

    uvw::runtime::avatar::AnimationClip clip;
    clip.clipId = "root-walk";
    clip.displayName = "Root Walk";
    clip.durationSeconds = 1.0f;
    uvw::runtime::avatar::BoneTrack track;
    track.targetBoneId = CanonicalBones::Hips;
    track.translations = {
        {0.0f, glm::vec3(0, 0, 0)},
        {1.0f, glm::vec3(0, 0.5f, 0)}
    };
    clip.tracks.push_back(track);

    AnimationRetargetOptions options;
    options.translationReference = uvw::runtime::avatar::TranslationReferenceMode::RootMotionOnly;
    const auto target = makeTargetAvatar();
    const auto result = AnimationRetargeter{}.retarget(clip, source, target, options);
    REQUIRE(result.success);
    REQUIRE(result.animation.tracks.empty());
    REQUIRE(result.animation.rootMotionTranslations.size() == 2);
    REQUIRE(result.animation.rootMotionTranslations.front().value == glm::vec3(0.0f));
    REQUIRE(result.animation.rootMotionTranslations.back().value.x == Catch::Approx(0.0f).margin(1e-5f));
    REQUIRE(result.animation.rootMotionTranslations.back().value.y == Catch::Approx(0.5f).margin(1e-5f));
    REQUIRE(result.animation.rootMotionTranslations.back().value.z == Catch::Approx(0.0f).margin(1e-5f));
    REQUIRE(uvw::runtime::avatar::validateAnimationClip(result.animation));
}
