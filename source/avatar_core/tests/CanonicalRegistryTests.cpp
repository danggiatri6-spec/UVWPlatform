#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "uvw/avatar/BindPose.hpp"
#include "uvw/avatar/CanonicalBoneRegistry.hpp"
#include "uvw/avatar/CanonicalReferencePose.hpp"
#include "uvw/avatar/HumanoidMapping.hpp"
#include "uvw/avatar/SkeletonDefinition.hpp"

using namespace uvw::avatar;
using Catch::Matchers::WithinAbs;

namespace {

SkeletonDefinition buildMinimal15Skeleton(CanonicalRigBinding* bindingOut = nullptr) {
    SkeletonDefinition skel;
    const JointIndex hips = skel.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex spine = skel.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex head = skel.addJoint("Head", spine, Transform{{0.0f, 0.4f, 0.0f}});

    const JointIndex lUpperArm = skel.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.3f, 0.0f}});
    const JointIndex lLowerArm = skel.addJoint("LeftLowerArm", lUpperArm, Transform{{0.3f, 0.0f, 0.0f}});
    const JointIndex lHand = skel.addJoint("LeftHand", lLowerArm, Transform{{0.25f, 0.0f, 0.0f}});

    const JointIndex rUpperArm = skel.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.3f, 0.0f}});
    const JointIndex rLowerArm = skel.addJoint("RightLowerArm", rUpperArm, Transform{{-0.3f, 0.0f, 0.0f}});
    const JointIndex rHand = skel.addJoint("RightHand", rLowerArm, Transform{{-0.25f, 0.0f, 0.0f}});

    const JointIndex lUpperLeg = skel.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.05f, 0.0f}});
    const JointIndex lLowerLeg = skel.addJoint("LeftLowerLeg", lUpperLeg, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex lFoot = skel.addJoint("LeftFoot", lLowerLeg, Transform{{0.0f, -0.45f, 0.0f}});

    const JointIndex rUpperLeg = skel.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.05f, 0.0f}});
    const JointIndex rLowerLeg = skel.addJoint("RightLowerLeg", rUpperLeg, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex rFoot = skel.addJoint("RightFoot", rLowerLeg, Transform{{0.0f, -0.45f, 0.0f}});

    if (bindingOut) {
        bindingOut->clear();
        bindingOut->bind(CanonicalBones::Hips, hips);
        bindingOut->bind(CanonicalBones::Spine, spine);
        bindingOut->bind(CanonicalBones::Head, head);
        bindingOut->bind(CanonicalBones::LeftUpperArm, lUpperArm);
        bindingOut->bind(CanonicalBones::LeftLowerArm, lLowerArm);
        bindingOut->bind(CanonicalBones::LeftHand, lHand);
        bindingOut->bind(CanonicalBones::RightUpperArm, rUpperArm);
        bindingOut->bind(CanonicalBones::RightLowerArm, rLowerArm);
        bindingOut->bind(CanonicalBones::RightHand, rHand);
        bindingOut->bind(CanonicalBones::LeftUpperLeg, lUpperLeg);
        bindingOut->bind(CanonicalBones::LeftLowerLeg, lLowerLeg);
        bindingOut->bind(CanonicalBones::LeftFoot, lFoot);
        bindingOut->bind(CanonicalBones::RightUpperLeg, rUpperLeg);
        bindingOut->bind(CanonicalBones::RightLowerLeg, rLowerLeg);
        bindingOut->bind(CanonicalBones::RightFoot, rFoot);
    }
    return skel;
}

} // namespace

TEST_CASE("CanonicalBoneRegistry stable BoneIDs and counts", "[registry]") {
    REQUIRE(CanonicalBoneRegistry::requiredCoreCount() == 15);
    REQUIRE(CanonicalBoneRegistry::allBones().size() == 64);

    REQUIRE(CanonicalBones::Hips == 1u);
    REQUIRE(CanonicalBones::Head == 6u);
    REQUIRE(CanonicalBones::LeftThumbProximal == 0x0100u);
    REQUIRE(CanonicalBones::RightLittleDistal == 0x011Du);
    REQUIRE(CanonicalBones::LeftEye == 0x0200u);
    REQUIRE(CanonicalBones::LeftUpperArmTwist == 576u);
    REQUIRE(CanonicalBones::RightLowerLegTwist == 583u);

    const CanonicalReferencePose malePose = CanonicalReferencePose::buildScaledTPose(BodyProportionProfile::maleDefault());
    const CanonicalReferencePose femalePose = CanonicalReferencePose::buildScaledTPose(BodyProportionProfile::femaleDefault());
    REQUIRE(malePose.localTransform(CanonicalBones::LeftUpperArm)->translation.x >
            femalePose.localTransform(CanonicalBones::LeftUpperArm)->translation.x);
    REQUIRE(femalePose.localTransform(CanonicalBones::LeftUpperLeg)->translation.x >
            malePose.localTransform(CanonicalBones::LeftUpperLeg)->translation.x);

    const BoneDefinition* headDef = CanonicalBoneRegistry::findById(CanonicalBones::Head);
    REQUIRE(headDef != nullptr);
    REQUIRE(headDef->name == "Head");
    REQUIRE(headDef->tier == BoneTier::Core);
    REQUIRE(headDef->required);

    REQUIRE(CanonicalBoneRegistry::isValidCustomBoneId(4096u));
    REQUIRE_FALSE(CanonicalBoneRegistry::isValidCustomBoneId(286u));
}

TEST_CASE("CanonicalRigBinding decouples BoneID from JointIndex and handles missing Neck", "[registry][binding]") {
    CanonicalRigBinding binding;
    const SkeletonDefinition skel = buildMinimal15Skeleton(&binding);

    std::vector<std::string> errors;
    REQUIRE(binding.validate(skel, &errors));
    REQUIRE(errors.empty());

    const RigCapabilities caps = binding.computeCapabilities();
    REQUIRE(caps.hasCoreComplete);
    REQUIRE_FALSE(caps.hasNeck);
    REQUIRE_FALSE(caps.hasLeftFingers);
    REQUIRE(binding.findJoint(CanonicalBones::Neck) == kInvalidJointIndex);

    // Reorder joints in a new skeleton (legs before arms): BoneID remains identical, JointIndex changes!
    SkeletonDefinition reordered;
    const JointIndex rHips = reordered.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex rLegs = reordered.addJoint("LeftUpperLeg", rHips, Transform{{0.1f, -0.05f, 0.0f}});
    const JointIndex rSpine = reordered.addJoint("Spine", rHips, Transform{{0.0f, 0.2f, 0.0f}});

    CanonicalRigBinding reorderedBinding;
    reorderedBinding.bind(CanonicalBones::Hips, rHips);
    reorderedBinding.bind(CanonicalBones::LeftUpperLeg, rLegs);
    reorderedBinding.bind(CanonicalBones::Spine, rSpine);

    REQUIRE(reorderedBinding.findJoint(CanonicalBones::Spine) == 2);
    REQUIRE(binding.findJoint(CanonicalBones::Spine) == 1);
    REQUIRE(reorderedBinding.findBone(2) == CanonicalBones::Spine);
}

TEST_CASE("RigCapabilities requires all 15 finger bones per hand", "[registry][capabilities]") {
    CanonicalRigBinding binding;
    SkeletonDefinition skel = buildMinimal15Skeleton(&binding);

    const auto addFingerChain = [&](BoneID proximal, BoneID intermediate, BoneID distal,
                                    const char* baseName, JointIndex hand) {
        const JointIndex proximalIndex = skel.addJoint(std::string(baseName) + "_Proximal", hand,
                                                        Transform{{0.03f, 0.0f, 0.0f}});
        const JointIndex intermediateIndex = skel.addJoint(std::string(baseName) + "_Intermediate", proximalIndex,
                                                            Transform{{0.02f, 0.0f, 0.0f}});
        const JointIndex distalIndex = skel.addJoint(std::string(baseName) + "_Distal", intermediateIndex,
                                                      Transform{{0.01f, 0.0f, 0.0f}});
        REQUIRE(binding.bind(proximal, proximalIndex));
        REQUIRE(binding.bind(intermediate, intermediateIndex));
        REQUIRE(binding.bind(distal, distalIndex));
    };

    // A single mapped proximal joint must not advertise a complete hand.
    const JointIndex leftIndex = skel.addJoint("LeftIndexProximal", binding.findJoint(CanonicalBones::LeftHand),
                                               Transform{{0.03f, 0.0f, 0.0f}});
    REQUIRE(binding.bind(CanonicalBones::LeftIndexProximal, leftIndex));
    REQUIRE_FALSE(binding.computeCapabilities().hasLeftFingers);

    // A complete right hand has five digits with three segments each.
    const JointIndex rightHand = binding.findJoint(CanonicalBones::RightHand);
    addFingerChain(CanonicalBones::RightThumbProximal, CanonicalBones::RightThumbIntermediate,
                   CanonicalBones::RightThumbDistal, "RightThumb", rightHand);
    addFingerChain(CanonicalBones::RightIndexProximal, CanonicalBones::RightIndexIntermediate,
                   CanonicalBones::RightIndexDistal, "RightIndex", rightHand);
    addFingerChain(CanonicalBones::RightMiddleProximal, CanonicalBones::RightMiddleIntermediate,
                   CanonicalBones::RightMiddleDistal, "RightMiddle", rightHand);
    addFingerChain(CanonicalBones::RightRingProximal, CanonicalBones::RightRingIntermediate,
                   CanonicalBones::RightRingDistal, "RightRing", rightHand);
    addFingerChain(CanonicalBones::RightLittleProximal, CanonicalBones::RightLittleIntermediate,
                   CanonicalBones::RightLittleDistal, "RightLittle", rightHand);
    REQUIRE(binding.computeCapabilities().hasRightFingers);

    // Removing one distal mapping makes the hand incomplete again.
    CanonicalRigBinding incomplete;
    SkeletonDefinition incompleteSkeleton = buildMinimal15Skeleton(&incomplete);
    const JointIndex incompleteHand = incomplete.findJoint(CanonicalBones::RightHand);
    const auto addIncompleteChain = [&](BoneID proximal, BoneID intermediate, BoneID distal,
                                        const char* baseName) {
        const JointIndex p = incompleteSkeleton.addJoint(std::string(baseName) + "_P", incompleteHand,
                                                          Transform{{0.03f, 0.0f, 0.0f}});
        const JointIndex m = incompleteSkeleton.addJoint(std::string(baseName) + "_M", p,
                                                          Transform{{0.02f, 0.0f, 0.0f}});
        REQUIRE(incomplete.bind(proximal, p));
        REQUIRE(incomplete.bind(intermediate, m));
        if (distal != CanonicalBones::RightLittleDistal) {
            const JointIndex d = incompleteSkeleton.addJoint(std::string(baseName) + "_D", m,
                                                              Transform{{0.01f, 0.0f, 0.0f}});
            REQUIRE(incomplete.bind(distal, d));
        }
    };
    addIncompleteChain(CanonicalBones::RightThumbProximal, CanonicalBones::RightThumbIntermediate,
                       CanonicalBones::RightThumbDistal, "Thumb");
    addIncompleteChain(CanonicalBones::RightIndexProximal, CanonicalBones::RightIndexIntermediate,
                       CanonicalBones::RightIndexDistal, "Index");
    addIncompleteChain(CanonicalBones::RightMiddleProximal, CanonicalBones::RightMiddleIntermediate,
                       CanonicalBones::RightMiddleDistal, "Middle");
    addIncompleteChain(CanonicalBones::RightRingProximal, CanonicalBones::RightRingIntermediate,
                       CanonicalBones::RightRingDistal, "Ring");
    addIncompleteChain(CanonicalBones::RightLittleProximal, CanonicalBones::RightLittleIntermediate,
                       CanonicalBones::RightLittleDistal, "Little");
    REQUIRE_FALSE(incomplete.computeCapabilities().hasRightFingers);
}

TEST_CASE("CanonicalRigBinding supports Custom Rig and HumanoidMapping interop", "[registry][custom]") {
    CanonicalRigBinding binding;
    SkeletonDefinition skel = buildMinimal15Skeleton(&binding);

    const JointIndex headIdx = binding.findJoint(CanonicalBones::Head);
    const JointIndex hairIdx = skel.addJoint("Hair_Tail_01", headIdx, Transform{{0.0f, 0.05f, -0.1f}});
    REQUIRE(binding.addCustomBone(CustomBoneEntry{4096u, "Hair_Tail_01", hairIdx, CanonicalBones::Head, CustomBoneRole::Spring}));

    std::vector<std::string> errors;
    REQUIRE(binding.validate(skel, &errors));
    REQUIRE(binding.computeCapabilities().customBoneCount == 1);

    // Legacy Milestone 1A HumanoidMapping interop
    HumanoidMapping legacy;
    legacy.setMapping(HumanoidBone::Hips, 0);
    legacy.setMapping(HumanoidBone::Spine, 1);
    legacy.setMapping(HumanoidBone::Head, 2);
    const CanonicalRigBinding converted = CanonicalRigBinding::fromLegacyMapping(legacy);
    REQUIRE(converted.findJoint(CanonicalBones::Hips) == 0);
    REQUIRE(converted.findJoint(CanonicalBones::Head) == 2);
}

TEST_CASE("CanonicalReferencePose T-Pose validation and L/R symmetry", "[reference_pose]") {
    const CanonicalReferencePose tPose = CanonicalReferencePose::buildCanonicalTPose();
    const ReferencePoseValidationResult res = ReferencePoseValidator::validate(tPose);
    REQUIRE(res.valid);
    REQUIRE(res.errors.empty());

    const glm::mat4* lArm = tPose.modelMatrix(CanonicalBones::LeftUpperArm);
    const glm::mat4* rArm = tPose.modelMatrix(CanonicalBones::RightUpperArm);
    REQUIRE(lArm != nullptr);
    REQUIRE(rArm != nullptr);
    REQUIRE((*lArm)[3].x > 0.0f);
    REQUIRE((*rArm)[3].x < 0.0f);
    REQUIRE_THAT((*lArm)[3].x + (*rArm)[3].x, WithinAbs(0.0f, 1e-5f));

    // Also validate from minimal 15-bone skeleton (missing Neck)
    CanonicalRigBinding binding;
    const SkeletonDefinition skel = buildMinimal15Skeleton(&binding);
    CanonicalReferencePose skelRef;
    REQUIRE(skelRef.buildFromSkeleton(skel, binding));
    const ReferencePoseValidationResult skelRes = ReferencePoseValidator::validate(skelRef, &binding);
    REQUIRE(skelRes.valid);
}

TEST_CASE("Milestone 1C-1.1 audit: Custom conflicts, namespaces, BindPose isolation, and asymmetry", "[audit]") {
    CanonicalRigBinding binding;
    SkeletonDefinition skel = buildMinimal15Skeleton(&binding);

    // 1. Existing BoneID / JointIndex collision cannot be reassigned
    const JointIndex spineIdx = binding.findJoint(CanonicalBones::Spine);
    REQUIRE_FALSE(binding.bind(CanonicalBones::Chest, spineIdx));

    // 2. Custom Bone ID conflict & different namespaces
    const JointIndex headIdx = binding.findJoint(CanonicalBones::Head);
    const JointIndex hairTailIdx = skel.addJoint("hair:tail_01", headIdx, Transform{{0.0f, 0.05f, -0.1f}});
    const JointIndex clothTailIdx = skel.addJoint("cloth:tail_01", spineIdx, Transform{{0.0f, 0.0f, -0.1f}});

    REQUIRE(binding.addCustomBone(CustomBoneEntry{4096u, "hair:tail_01", hairTailIdx, CanonicalBones::Head, CustomBoneRole::Spring}));
    // Duplicate Custom BoneID 4096 must fail
    REQUIRE_FALSE(binding.addCustomBone(CustomBoneEntry{4096u, "cloth:tail_01", clothTailIdx, CanonicalBones::Spine, CustomBoneRole::Spring}));
    // Different BoneID 4097 with distinct namespace succeeds
    REQUIRE(binding.addCustomBone(CustomBoneEntry{4097u, "cloth:tail_01", clothTailIdx, CanonicalBones::Spine, CustomBoneRole::Spring}));
    REQUIRE(binding.computeCapabilities().customBoneCount == 2);

    // 3. ReferencePose does not modify BindPose / IBM
    BindPose bindPose;
    REQUIRE(bindPose.buildFromSkeleton(skel));
    const glm::mat4 ibmHeadBefore = bindPose.inverseBindMatrix(headIdx);

    CanonicalReferencePose skelRef;
    REQUIRE(skelRef.buildFromSkeleton(skel, binding));
    const glm::mat4 ibmHeadAfter = bindPose.inverseBindMatrix(headIdx);
    REQUIRE(ibmHeadBefore == ibmHeadAfter);

    // 4. Asymmetric actual skeleton is allowed (not rejected by canonical symmetry rule)
    SkeletonDefinition asymSkel = buildMinimal15Skeleton();
    const JointIndex rArmIdx = asymSkel.findJoint("RightUpperArm");
    // Modify RightUpperArm translation to be asymmetric (-0.12 vs Left +0.20)
    // Rebuild via re-adding asymmetric skeleton
    SkeletonDefinition asym;
    const JointIndex aHips = asym.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex aSpine = asym.addJoint("Spine", aHips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex aHead = asym.addJoint("Head", aSpine, Transform{{0.0f, 0.4f, 0.0f}});
    const JointIndex aLUA = asym.addJoint("LeftUpperArm", aSpine, Transform{{0.25f, 0.3f, 0.0f}});
    const JointIndex aLLA = asym.addJoint("LeftLowerArm", aLUA, Transform{{0.3f, 0.0f, 0.0f}});
    const JointIndex aLH = asym.addJoint("LeftHand", aLLA, Transform{{0.25f, 0.0f, 0.0f}});
    const JointIndex aRUA = asym.addJoint("RightUpperArm", aSpine, Transform{{-0.14f, 0.28f, 0.0f}});
    const JointIndex aRLA = asym.addJoint("RightLowerArm", aRUA, Transform{{-0.25f, 0.0f, 0.0f}});
    const JointIndex aRH = asym.addJoint("RightHand", aRLA, Transform{{-0.20f, 0.0f, 0.0f}});
    const JointIndex aLUL = asym.addJoint("LeftUpperLeg", aHips, Transform{{0.1f, -0.05f, 0.0f}});
    const JointIndex aLLL = asym.addJoint("LeftLowerLeg", aLUL, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex aLF = asym.addJoint("LeftFoot", aLLL, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex aRUL = asym.addJoint("RightUpperLeg", aHips, Transform{{-0.1f, -0.05f, 0.0f}});
    const JointIndex aRLL = asym.addJoint("RightLowerLeg", aRUL, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex aRF = asym.addJoint("RightFoot", aRLL, Transform{{0.0f, -0.45f, 0.0f}});
    (void)rArmIdx;

    CanonicalRigBinding asymBind;
    asymBind.bind(CanonicalBones::Hips, aHips);
    asymBind.bind(CanonicalBones::Spine, aSpine);
    asymBind.bind(CanonicalBones::Head, aHead);
    asymBind.bind(CanonicalBones::LeftUpperArm, aLUA);
    asymBind.bind(CanonicalBones::LeftLowerArm, aLLA);
    asymBind.bind(CanonicalBones::LeftHand, aLH);
    asymBind.bind(CanonicalBones::RightUpperArm, aRUA);
    asymBind.bind(CanonicalBones::RightLowerArm, aRLA);
    asymBind.bind(CanonicalBones::RightHand, aRH);
    asymBind.bind(CanonicalBones::LeftUpperLeg, aLUL);
    asymBind.bind(CanonicalBones::LeftLowerLeg, aLLL);
    asymBind.bind(CanonicalBones::LeftFoot, aLF);
    asymBind.bind(CanonicalBones::RightUpperLeg, aRUL);
    asymBind.bind(CanonicalBones::RightLowerLeg, aRLL);
    asymBind.bind(CanonicalBones::RightFoot, aRF);

    CanonicalReferencePose asymRef;
    REQUIRE(asymRef.buildFromSkeleton(asym, asymBind));
    const ReferencePoseValidationResult asymRes = ReferencePoseValidator::validate(asymRef, &asymBind);
    REQUIRE(asymRes.valid);
}
