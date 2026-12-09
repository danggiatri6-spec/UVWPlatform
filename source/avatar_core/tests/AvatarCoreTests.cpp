#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

#include <glm/gtc/constants.hpp>

#include "uvw/avatar/BindPose.hpp"
#include "uvw/avatar/HumanoidBone.hpp"
#include "uvw/avatar/HumanoidMapping.hpp"
#include "uvw/avatar/MathTypes.hpp"
#include "uvw/avatar/PoseBuffer.hpp"
#include "uvw/avatar/SkeletonDefinition.hpp"
#include "uvw/avatar/SkeletonValidator.hpp"

using namespace uvw::avatar;
using Catch::Matchers::WithinAbs;

namespace {

void expectMat4Near(const glm::mat4& a, const glm::mat4& b, float eps = 1e-5f) {
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            REQUIRE_THAT(a[col][row], WithinAbs(b[col][row], eps));
        }
    }
}

void expectVec3Near(const glm::vec3& a, const glm::vec3& b, float eps = 1e-5f) {
    REQUIRE_THAT(a.x, WithinAbs(b.x, eps));
    REQUIRE_THAT(a.y, WithinAbs(b.y, eps));
    REQUIRE_THAT(a.z, WithinAbs(b.z, eps));
}

SkeletonDefinition buildCanonicalTestSkeleton(HumanoidMapping* mappingOut = nullptr) {
    SkeletonDefinition skel;

    const JointIndex hips = skel.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex spine = skel.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex head = skel.addJoint("Head", spine, Transform{{0.0f, 0.4f, 0.0f}});

    // Left arm extends along +X
    const JointIndex lUpperArm = skel.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.3f, 0.0f}});
    const JointIndex lLowerArm = skel.addJoint("LeftLowerArm", lUpperArm, Transform{{0.3f, 0.0f, 0.0f}});
    const JointIndex lHand = skel.addJoint("LeftHand", lLowerArm, Transform{{0.25f, 0.0f, 0.0f}});

    // Right arm extends along -X
    const JointIndex rUpperArm = skel.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.3f, 0.0f}});
    const JointIndex rLowerArm = skel.addJoint("RightLowerArm", rUpperArm, Transform{{-0.3f, 0.0f, 0.0f}});
    const JointIndex rHand = skel.addJoint("RightHand", rLowerArm, Transform{{-0.25f, 0.0f, 0.0f}});

    // Legs extend along -Y
    const JointIndex lUpperLeg = skel.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.05f, 0.0f}});
    const JointIndex lLowerLeg = skel.addJoint("LeftLowerLeg", lUpperLeg, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex lFoot = skel.addJoint("LeftFoot", lLowerLeg, Transform{{0.0f, -0.45f, 0.0f}});

    const JointIndex rUpperLeg = skel.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.05f, 0.0f}});
    const JointIndex rLowerLeg = skel.addJoint("RightLowerLeg", rUpperLeg, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex rFoot = skel.addJoint("RightFoot", rLowerLeg, Transform{{0.0f, -0.45f, 0.0f}});

    if (mappingOut) {
        mappingOut->clear();
        mappingOut->setMapping(HumanoidBone::Hips, hips);
        mappingOut->setMapping(HumanoidBone::Spine, spine);
        mappingOut->setMapping(HumanoidBone::Head, head);
        mappingOut->setMapping(HumanoidBone::LeftUpperArm, lUpperArm);
        mappingOut->setMapping(HumanoidBone::LeftLowerArm, lLowerArm);
        mappingOut->setMapping(HumanoidBone::LeftHand, lHand);
        mappingOut->setMapping(HumanoidBone::RightUpperArm, rUpperArm);
        mappingOut->setMapping(HumanoidBone::RightLowerArm, rLowerArm);
        mappingOut->setMapping(HumanoidBone::RightHand, rHand);
        mappingOut->setMapping(HumanoidBone::LeftUpperLeg, lUpperLeg);
        mappingOut->setMapping(HumanoidBone::LeftLowerLeg, lLowerLeg);
        mappingOut->setMapping(HumanoidBone::LeftFoot, lFoot);
        mappingOut->setMapping(HumanoidBone::RightUpperLeg, rUpperLeg);
        mappingOut->setMapping(HumanoidBone::RightLowerLeg, rLowerLeg);
        mappingOut->setMapping(HumanoidBone::RightFoot, rFoot);
    }

    return skel;
}

} // namespace

TEST_CASE("Quaternion explicit XYZW serialization round-trip and right-handed rotation", "[math]") {
    const float halfPi = glm::half_pi<float>();
    // +90 deg around +Y (Up): +Z (Forward) rotates to +X (Avatar Left)
    const glm::quat qRotY = glm::angleAxis(halfPi, glm::vec3{0.0f, 1.0f, 0.0f});

    const QuatXYZW serialized = toQuatXYZW(qRotY);
    REQUIRE_THAT(serialized.x, WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(serialized.y, WithinAbs(std::sin(halfPi * 0.5f), 1e-6f));
    REQUIRE_THAT(serialized.z, WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(serialized.w, WithinAbs(std::cos(halfPi * 0.5f), 1e-6f));

    const glm::quat deserialized = fromQuatXYZW(serialized);
    const glm::vec3 forward{0.0f, 0.0f, 1.0f};
    const glm::vec3 rotated = deserialized * forward;
    expectVec3Near(rotated, glm::vec3{1.0f, 0.0f, 0.0f});
}

TEST_CASE("Transform TRS composition order (T * R * S) and column-major layout", "[math]") {
    Transform t;
    t.translation = {1.0f, 2.0f, 3.0f};
    t.rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 1.0f, 0.0f});
    t.scale = {2.0f, 3.0f, 4.0f};

    const glm::mat4 m = t.toMatrix();
    // Column-major: column 3 holds translation
    expectVec3Near(glm::vec3(m[3]), glm::vec3{1.0f, 2.0f, 3.0f});

    // Apply to point (0, 0, 1):
    // 1. Scale: (0, 0, 4)
    // 2. Rotate +90 deg around +Y: (4, 0, 0)
    // 3. Translate: (5, 2, 3)
    const glm::vec4 out = m * glm::vec4{0.0f, 0.0f, 1.0f, 1.0f};
    expectVec3Near(glm::vec3(out), glm::vec3{5.0f, 2.0f, 3.0f});

    // Verify Transform::compose matches matrix multiplication when uniform scale
    Transform parent{{1.0f, 0.0f, 0.0f}, glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 1.0f, 0.0f}), {2.0f, 2.0f, 2.0f}};
    Transform child{{0.0f, 0.0f, 1.0f}, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}};
    const Transform composed = Transform::compose(parent, child);
    expectMat4Near(composed.toMatrix(), parent.toMatrix() * child.toMatrix());
}

TEST_CASE("BindPose and Inverse Bind Matrix invertibility", "[bindpose]") {
    const SkeletonDefinition skel = buildCanonicalTestSkeleton();
    BindPose bindPose;
    REQUIRE(bindPose.buildFromSkeleton(skel));
    REQUIRE(bindPose.jointCount() == skel.jointCount());

    for (std::size_t i = 0; i < bindPose.jointCount(); ++i) {
        const auto idx = static_cast<JointIndex>(i);
        const glm::mat4 product1 = bindPose.modelMatrix(idx) * bindPose.inverseBindMatrix(idx);
        const glm::mat4 product2 = bindPose.inverseBindMatrix(idx) * bindPose.modelMatrix(idx);
        expectMat4Near(product1, glm::mat4(1.0f));
        expectMat4Near(product2, glm::mat4(1.0f));
    }

    // Verify LeftHand model bind position:
    // Hips(0,1,0) + Spine(0,0.2,0) + LeftUpperArm(0.2,0.3,0) + LeftLowerArm(0.3,0,0) + LeftHand(0.25,0,0)
    // = (0.75, 1.5, 0)
    const JointIndex lHand = skel.findJoint("LeftHand");
    REQUIRE(lHand != kInvalidJointIndex);
    expectVec3Near(glm::vec3(bindPose.modelMatrix(lHand)[3]), glm::vec3{0.75f, 1.5f, 0.0f});
}

TEST_CASE("PoseBuffer FK evaluation and skin matrix identity at bind pose", "[pose][fk]") {
    const SkeletonDefinition skel = buildCanonicalTestSkeleton();
    BindPose bindPose;
    REQUIRE(bindPose.buildFromSkeleton(skel));

    PoseBuffer pose;
    pose.resetToBindPose(bindPose);
    REQUIRE(pose.evaluateFK(skel));
    REQUIRE(pose.computeSkinMatrices(bindPose));

    // At bind pose, all skin matrices must equal Identity
    for (std::size_t i = 0; i < pose.jointCount(); ++i) {
        const auto idx = static_cast<JointIndex>(i);
        expectMat4Near(pose.skinMatrix(idx), glm::mat4(1.0f));
    }

    // Rotate LeftUpperArm +90 deg around +Y (forward):
    // Local child offset LeftLowerArm (0.3,0,0) + LeftHand (0.25,0,0) = (0.55,0,0)
    // Under +90 deg Y rotation, +X rotates to -Z!
    // So LeftHand moves from (0.75, 1.5, 0) to (0.2, 1.5, -0.55)
    const JointIndex lUpperArm = skel.findJoint("LeftUpperArm");
    const JointIndex lHand = skel.findJoint("LeftHand");
    Transform upperArmTx = pose.localTransform(lUpperArm);
    upperArmTx.rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 1.0f, 0.0f});
    pose.setLocalTransform(lUpperArm, upperArmTx);

    REQUIRE(pose.evaluateFK(skel));
    REQUIRE(pose.computeSkinMatrices(bindPose));
    expectVec3Near(glm::vec3(pose.modelMatrix(lHand)[3]), glm::vec3{0.2f, 1.5f, -0.55f});

    // Transforming bind-space hand origin (0.75, 1.5, 0) by skinMatrix(lHand) must yield (0.2, 1.5, -0.55)
    const glm::vec4 skinnedPos = pose.skinMatrix(lHand) * glm::vec4{0.75f, 1.5f, 0.0f, 1.0f};
    expectVec3Near(glm::vec3(skinnedPos), glm::vec3{0.2f, 1.5f, -0.55f});
}

TEST_CASE("SkeletonValidator rejects invalid skeletons", "[validator]") {
    SECTION("Empty skeleton") {
        SkeletonDefinition empty;
        const auto res = SkeletonValidator::validate(empty);
        REQUIRE_FALSE(res.valid);
    }

    SECTION("Parent-before-child violation / cycle") {
        SkeletonDefinition bad;
        bad.addJoint("Root", 1, Transform{}); // parent index 1 >= 0!
        bad.addJoint("Child", 0, Transform{});
        const auto res = SkeletonValidator::validate(bad);
        REQUIRE_FALSE(res.valid);
    }

    SECTION("Duplicate joint names") {
        SkeletonDefinition bad;
        bad.addJoint("Hips", kInvalidJointIndex, Transform{});
        bad.addJoint("Hips", 0, Transform{});
        const auto res = SkeletonValidator::validate(bad);
        REQUIRE_FALSE(res.valid);
    }

    SECTION("Zero scale") {
        SkeletonDefinition bad;
        Transform t;
        t.scale = {1.0f, 0.0f, 1.0f};
        bad.addJoint("Hips", kInvalidJointIndex, t);
        const auto res = SkeletonValidator::validate(bad);
        REQUIRE_FALSE(res.valid);
    }
}

TEST_CASE("HumanoidMapping detects missing required bones and duplicate assignments", "[mapping]") {
    HumanoidMapping mapping;
    const SkeletonDefinition skel = buildCanonicalTestSkeleton(&mapping);

    std::vector<std::string> errors;
    REQUIRE(mapping.validate(skel, &errors));
    REQUIRE(errors.empty());
    REQUIRE(mapping.missingRequiredBones().empty());
    REQUIRE(mapping.getHumanoidBone(skel.findJoint("Head")) == HumanoidBone::Head);

    // Clear Head (required bone)
    mapping.setMapping(HumanoidBone::Head, kInvalidJointIndex);
    REQUIRE_FALSE(mapping.validate(skel, &errors));
    REQUIRE(mapping.missingRequiredBones().size() == 1);
    REQUIRE(mapping.missingRequiredBones()[0] == HumanoidBone::Head);

    // Duplicate assignment
    mapping.setMapping(HumanoidBone::Head, skel.findJoint("Spine"));
    errors.clear();
    REQUIRE_FALSE(mapping.validate(skel, &errors));
    REQUIRE_FALSE(errors.empty());
}

TEST_CASE("SkeletonDefinition::findJoint supports non-owning string_view lookup", "[skeleton][lookup]") {
    const SkeletonDefinition skel = buildCanonicalTestSkeleton();

    const std::string_view existingName{"LeftHand"};
    REQUIRE(skel.findJoint(existingName) == skel.findJoint("LeftHand"));
    REQUIRE(skel.findJoint(std::string_view{"MissingJoint"}) == kInvalidJointIndex);
}
