#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <cmath>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

#include "uvw/runtime/avatar/SkeletonProfile.hpp"

using namespace uvw::avatar;
using namespace uvw::runtime::avatar;

namespace {

bool makeProfile(
    bool target,
    SkeletonProfile& out,
    std::string* error = nullptr) {
    SkeletonDefinition skeleton;
    CanonicalRigBinding binding;
    const JointIndex hips = skeleton.addJoint(
        "Hips", kInvalidJointIndex,
        Transform{{0.0f, target ? 1.1f : 1.0f, 0.0f}});
    const glm::quat sourceRestRotation =
        glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 0.0f, 1.0f});
    const JointIndex arm = skeleton.addJoint(
        "LeftUpperArm", hips,
        Transform{
            glm::vec3{target ? 0.5f : 0.25f, 0.0f, 0.0f},
            target ? glm::quat{1.0f, 0.0f, 0.0f, 0.0f} : sourceRestRotation,
            glm::vec3{1.0f}});
    REQUIRE(binding.bind(CanonicalBones::Hips, hips));
    REQUIRE(binding.bind(CanonicalBones::LeftUpperArm, arm));
    return SkeletonProfile::build(skeleton, binding, out, error);
}

} // namespace

TEST_CASE("Skeleton profiles accept partial source rigs and retarget rest orientation", "[retarget][profile]") {
    SkeletonProfile sourceProfile;
    SkeletonProfile targetProfile;
    std::string error;
    REQUIRE(makeProfile(false, sourceProfile, &error));
    REQUIRE(error.empty());
    REQUIRE(makeProfile(true, targetProfile, &error));

    AnimationClip source;
    source.clipId = "bvh.walk";
    source.displayName = "Walk";
    source.durationSeconds = 1.0f;

    BoneTrack hips;
    hips.targetBoneId = CanonicalBones::Hips;
    hips.translations = {
        {0.0f, {0.0f, 1.0f, 0.0f}},
        {1.0f, {0.1f, 1.0f, 0.0f}}
    };
    source.tracks.push_back(hips);

    const glm::quat sourceRest =
        glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 0.0f, 1.0f});
    const glm::quat motionDelta =
        glm::angleAxis(glm::radians(30.0f), glm::vec3{0.0f, 1.0f, 0.0f});
    BoneTrack arm;
    arm.targetBoneId = CanonicalBones::LeftUpperArm;
    arm.rotations = {{0.0f, sourceRest * motionDelta}};
    arm.translations = {{0.0f, {0.35f, 0.0f, 0.0f}}};
    source.tracks.push_back(arm);

    const auto result = AnimationRetargeter::retarget(
        source, sourceProfile, targetProfile);
    REQUIRE(result.success);
    REQUIRE(result.mappedTrackCount == 2);
    REQUIRE(result.skippedTrackCount == 0);
    REQUIRE(result.clip.tracks.size() == 2);

    const auto& outHips = result.clip.tracks[0];
    REQUIRE(outHips.targetBoneId == CanonicalBones::Hips);
    REQUIRE(outHips.translations.size() == 2);
    REQUIRE(outHips.translations[0].value.y == Catch::Approx(1.1f).margin(1e-5f));
    REQUIRE(outHips.translations[1].value.x == Catch::Approx(0.1f).margin(1e-5f));

    const auto& outArm = result.clip.tracks[1];
    REQUIRE(outArm.translations.size() == 1);
    REQUIRE(outArm.translations[0].value.x == Catch::Approx(0.7f).margin(1e-5f));
    REQUIRE(outArm.rotations.size() == 1);
    const glm::quat expected = glm::normalize(motionDelta);
    const glm::quat actual = glm::normalize(outArm.rotations[0].value);
    REQUIRE(std::abs(glm::dot(expected, actual)) == Catch::Approx(1.0f).margin(1e-5f));
}

TEST_CASE("Retargeter skips bones absent from target profile without fuzzy remapping", "[retarget][mapping]") {
    SkeletonProfile sourceProfile;
    SkeletonProfile targetProfile;
    REQUIRE(makeProfile(false, sourceProfile));
    REQUIRE(makeProfile(true, targetProfile));

    AnimationClip source;
    source.clipId = "partial";
    source.durationSeconds = 0.5f;

    BoneTrack mapped;
    mapped.targetBoneId = CanonicalBones::LeftUpperArm;
    mapped.rotations = {{0.0f, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}}};
    source.tracks.push_back(mapped);

    // A known canonical bone that is not in either partial profile is not guessed.
    BoneTrack absent;
    absent.targetBoneId = CanonicalBones::Head;
    absent.rotations = {{0.0f, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}}};
    source.tracks.push_back(absent);

    const auto result = AnimationRetargeter::retarget(
        source, sourceProfile, targetProfile);
    REQUIRE(result.success);
    REQUIRE(result.mappedTrackCount == 1);
    REQUIRE(result.skippedTrackCount == 1);
    REQUIRE(result.clip.tracks.size() == 1);
    REQUIRE_FALSE(result.diagnostics.empty());
}

TEST_CASE("Retargeter rejects invalid options and malformed source clips", "[retarget][validation]") {
    SkeletonProfile sourceProfile;
    SkeletonProfile targetProfile;
    REQUIRE(makeProfile(false, sourceProfile));
    REQUIRE(makeProfile(true, targetProfile));

    AnimationClip source;
    source.clipId = "bad";
    source.durationSeconds = 1.0f;
    BoneTrack track;
    track.targetBoneId = CanonicalBones::Hips;
    track.rotations = {{0.0f, glm::quat{0.0f, 0.0f, 0.0f, 0.0f}}};
    source.tracks.push_back(track);

    REQUIRE_FALSE(AnimationRetargeter::retarget(
        source, sourceProfile, targetProfile).success);

    source.tracks.clear();
    track.rotations = {{0.0f, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}}};
    source.tracks.push_back(track);
    AnimationRetargetOptions options;
    options.minSegmentScale = 2.0f;
    options.maxSegmentScale = 1.0f;
    REQUIRE_FALSE(AnimationRetargeter::retarget(
        source, sourceProfile, targetProfile, options).success);
}

TEST_CASE("Retargeter converts source axes and supports first-key translation references", "[retarget][axis]") {
    SkeletonProfile sourceProfile;
    SkeletonProfile targetProfile;
    REQUIRE(makeProfile(true, targetProfile));

    SkeletonProfileBone sourceHips;
    sourceHips.boneId = CanonicalBones::Hips;
    sourceHips.restLocal.translation = {0.0f, 1.0f, 0.0f};
    sourceHips.sourceToCanonicalRotation =
        glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 0.0f, 1.0f});
    REQUIRE(SkeletonProfile::buildFromBones({sourceHips}, sourceProfile));

    AnimationClip source;
    source.clipId = "axis-conversion";
    source.durationSeconds = 1.0f;
    BoneTrack hips;
    hips.targetBoneId = CanonicalBones::Hips;
    const glm::quat sourceMotion =
        glm::angleAxis(glm::radians(30.0f), glm::vec3{1.0f, 0.0f, 0.0f});
    hips.rotations = {{0.0f, sourceMotion}};
    hips.translations = {{0.0f, {4.0f, 0.0f, 0.0f}}, {1.0f, {5.0f, 0.0f, 0.0f}}};
    source.tracks.push_back(hips);

    AnimationRetargetOptions options;
    options.translationReference = TranslationReferenceMode::FirstKey;
    const auto result = AnimationRetargeter::retarget(
        source, sourceProfile, targetProfile, options);
    REQUIRE(result.success);
    const auto& output = result.clip.tracks.front();
    REQUIRE(output.translations[0].value.x == Catch::Approx(0.0f).margin(1e-5f));
    REQUIRE(output.translations[1].value.x == Catch::Approx(1.0f).margin(1e-5f));
    REQUIRE(output.translations[0].value.y == Catch::Approx(1.1f).margin(1e-5f));

    const glm::quat expected = glm::angleAxis(
        glm::radians(30.0f), glm::vec3{0.0f, 1.0f, 0.0f});
    REQUIRE(std::abs(glm::dot(glm::normalize(output.rotations.front().value), expected)) ==
        Catch::Approx(1.0f).margin(1e-5f));
}

TEST_CASE("Translation policies retain root motion only or disable translations", "[retarget][translation]") {
    SkeletonProfile sourceProfile;
    SkeletonProfile targetProfile;
    REQUIRE(makeProfile(false, sourceProfile));
    REQUIRE(makeProfile(true, targetProfile));

    AnimationClip source;
    source.clipId = "translation-policy";
    source.durationSeconds = 1.0f;
    BoneTrack hips;
    hips.targetBoneId = CanonicalBones::Hips;
    hips.translations = {{0.0f, {0.0f, 1.0f, 0.0f}}, {1.0f, {0.2f, 1.0f, 0.0f}}};
    hips.rotations = {{0.0f, glm::quat{1,0,0,0}}};
    source.tracks.push_back(hips);
    BoneTrack arm;
    arm.targetBoneId = CanonicalBones::LeftUpperArm;
    arm.translations = {{0.0f, {0.25f, 0.0f, 0.0f}}, {1.0f, {0.35f, 0.0f, 0.0f}}};
    arm.rotations = {{0.0f, glm::quat{1,0,0,0}}};
    source.tracks.push_back(arm);

    AnimationRetargetOptions rootOnly;
    rootOnly.translationReference = TranslationReferenceMode::RootMotionOnly;
    const auto rootResult = AnimationRetargeter::retarget(source, sourceProfile, targetProfile, rootOnly);
    REQUIRE(rootResult.success);
    REQUIRE(rootResult.clip.tracks.size() == 2);
    REQUIRE(rootResult.clip.tracks[0].translations.size() == 2);
    REQUIRE(rootResult.clip.tracks[1].translations.empty());
    REQUIRE(rootResult.clip.tracks[1].rotations.size() == 1);

    AnimationRetargetOptions disabled;
    disabled.translationReference = TranslationReferenceMode::Disabled;
    const auto disabledResult = AnimationRetargeter::retarget(source, sourceProfile, targetProfile, disabled);
    REQUIRE(disabledResult.success);
    REQUIRE(disabledResult.clip.tracks[0].translations.empty());
    REQUIRE(disabledResult.clip.tracks[1].translations.empty());
    REQUIRE(disabledResult.clip.tracks[0].rotations.size() == 1);
}

TEST_CASE("Retargeted quaternion keys preserve hemisphere continuity", "[retarget][quaternion]") {
    SkeletonProfile sourceProfile;
    SkeletonProfile targetProfile;
    REQUIRE(makeProfile(false, sourceProfile));
    REQUIRE(makeProfile(true, targetProfile));

    AnimationClip source;
    source.clipId = "quaternion-sign";
    source.durationSeconds = 1.0f;
    BoneTrack arm;
    arm.targetBoneId = CanonicalBones::LeftUpperArm;
    const glm::quat q = glm::angleAxis(glm::radians(179.0f), glm::vec3{0, 1, 0});
    arm.rotations = {{0.0f, q}, {1.0f, -q}};
    source.tracks.push_back(arm);

    const auto result = AnimationRetargeter::retarget(source, sourceProfile, targetProfile);
    REQUIRE(result.success);
    REQUIRE(result.clip.tracks.front().rotations.size() == 2);
    REQUIRE(glm::dot(result.clip.tracks.front().rotations[0].value,
                     result.clip.tracks.front().rotations[1].value) >= 0.0f);
}
