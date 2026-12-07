#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <memory>
#include <limits>
#include <type_traits>

#include <glm/gtc/constants.hpp>

#include "uvw/runtime/avatar/AnimationPlayer.hpp"
#include "uvw/runtime/avatar/AnimationGraphPlayer.hpp"
#include "uvw/runtime/avatar/AvatarInstance.hpp"
#include "uvw/runtime/avatar/FacialAnimator.hpp"
#include "uvw/runtime/avatar/SkinPackage.hpp"

static_assert(!std::is_copy_constructible_v<uvw::runtime::avatar::AvatarInstance>);
static_assert(!std::is_copy_assignable_v<uvw::runtime::avatar::AvatarInstance>);
static_assert(std::is_move_constructible_v<uvw::runtime::avatar::AvatarInstance>);
static_assert(std::is_move_assignable_v<uvw::runtime::avatar::AvatarInstance>);

using namespace uvw::runtime::avatar;
using namespace uvw::asset;
using namespace uvw::avatar;
using Catch::Matchers::WithinAbs;

namespace {

MeshData makeTriMesh(const std::string& name) {
    MeshData m;
    m.name = name;
    m.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    m.normals = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    m.indices = {0, 1, 2};
    m.submeshes = {SubmeshRange{0, 3, 0}};
    m.recomputeBoundingBox();
    return m;
}

std::shared_ptr<AvatarAsset> makeSharedTestAsset() {
    auto asset = std::make_shared<AvatarAsset>();
    asset->identity.avatarUuid = "00000000-0000-4000-8000-0000000000bb";
    asset->identity.schemaVersion = "1.0.0";
    asset->metadata.displayName = "RuntimeTestAvatar";

    auto& skel = asset->deformSkeleton;
    const JointIndex hips = skel.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex spine = skel.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex head = skel.addJoint("Head", spine, Transform{{0.0f, 0.4f, 0.0f}});
    const JointIndex lua = skel.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.3f, 0.0f}});
    const JointIndex lla = skel.addJoint("LeftLowerArm", lua, Transform{{0.3f, 0.0f, 0.0f}});
    const JointIndex lh = skel.addJoint("LeftHand", lla, Transform{{0.25f, 0.0f, 0.0f}});
    const JointIndex rua = skel.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.3f, 0.0f}});
    const JointIndex rla = skel.addJoint("RightLowerArm", rua, Transform{{-0.3f, 0.0f, 0.0f}});
    const JointIndex rh = skel.addJoint("RightHand", rla, Transform{{-0.25f, 0.0f, 0.0f}});
    const JointIndex lul = skel.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.05f, 0.0f}});
    const JointIndex lll = skel.addJoint("LeftLowerLeg", lul, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex lf = skel.addJoint("LeftFoot", lll, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex rul = skel.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.05f, 0.0f}});
    const JointIndex rll = skel.addJoint("RightLowerLeg", rul, Transform{{0.0f, -0.45f, 0.0f}});
    const JointIndex rf = skel.addJoint("RightFoot", rll, Transform{{0.0f, -0.45f, 0.0f}});

    asset->canonicalRig.bind(CanonicalBones::Hips, hips);
    asset->canonicalRig.bind(CanonicalBones::Spine, spine);
    asset->canonicalRig.bind(CanonicalBones::Head, head);
    asset->canonicalRig.bind(CanonicalBones::LeftUpperArm, lua);
    asset->canonicalRig.bind(CanonicalBones::LeftLowerArm, lla);
    asset->canonicalRig.bind(CanonicalBones::LeftHand, lh);
    asset->canonicalRig.bind(CanonicalBones::RightUpperArm, rua);
    asset->canonicalRig.bind(CanonicalBones::RightLowerArm, rla);
    asset->canonicalRig.bind(CanonicalBones::RightHand, rh);
    asset->canonicalRig.bind(CanonicalBones::LeftUpperLeg, lul);
    asset->canonicalRig.bind(CanonicalBones::LeftLowerLeg, lll);
    asset->canonicalRig.bind(CanonicalBones::LeftFoot, lf);
    asset->canonicalRig.bind(CanonicalBones::RightUpperLeg, rul);
    asset->canonicalRig.bind(CanonicalBones::RightLowerLeg, rll);
    asset->canonicalRig.bind(CanonicalBones::RightFoot, rf);

    REQUIRE(asset->bindPose.buildFromSkeleton(asset->deformSkeleton));
    // Intentionally set CanonicalReferencePose to T-Pose while BindPose has its own skeleton transforms
    asset->canonicalRefPose = CanonicalReferencePose::buildCanonicalTPose();

    MaterialData m0;
    m0.name = "DefaultJacket";
    MaterialData m1;
    m1.name = "RedJacket";
    asset->materials.push_back(m0);
    asset->materials.push_back(m1);

    asset->meshes.push_back(makeTriMesh("HeadMesh"));
    asset->meshes.push_back(makeTriMesh("TeethMesh"));

    SkinningData skin;
    skin.meshIndex = 0;
    for (int v = 0; v < 3; ++v) {
        const SkinInfluence inf[1] = {{head, 1.0f}};
        skin.addVertexInfluences(inf);
    }
    asset->skinning.push_back(skin);

    MorphTargetData mtHead;
    mtHead.morphId = "head.smile";
    mtHead.name = "Head Smile";
    mtHead.meshIndex = 0;
    mtHead.positionDeltas = {{0, 0.01f, 0}, {0, 0.01f, 0}, {0, 0.01f, 0}};
    mtHead.defaultWeight = 0.0f;

    MorphTargetData mtTeeth;
    mtTeeth.morphId = "teeth.smile";
    mtTeeth.name = "Teeth Smile";
    mtTeeth.meshIndex = 1;
    mtTeeth.positionDeltas = {{0, 0.005f, 0}, {0, 0.005f, 0}, {0, 0.005f, 0}};
    mtTeeth.defaultWeight = 0.1f;

    asset->morphTargets.push_back(mtHead);
    asset->morphTargets.push_back(mtTeeth);

    LogicalExpression smile;
    smile.expressionId = "happy";
    smile.displayName = "Happy";
    smile.bindings = {{"head.smile", 1.0f}, {"teeth.smile", 0.8f}};
    asset->expressions.push_back(smile);

    AppearanceEntry jacket;
    jacket.itemId = "jacket_01";
    jacket.slot = AppearanceSlot::Clothing;
    jacket.visible = true;
    asset->appearance.entries.push_back(jacket);

    return asset;
}

} // namespace

TEST_CASE("1-6, 12. Two AvatarInstances share read-only AvatarAsset with full state isolation", "[runtime][isolation]") {
    const std::shared_ptr<const AvatarAsset> sharedAsset = makeSharedTestAsset();

    std::string errA, errB;
    AvatarInstance instA = AvatarInstance::create(sharedAsset, &errA);
    AvatarInstance instB = AvatarInstance::create(sharedAsset, &errB);

    REQUIRE(instA.isReady());
    REQUIRE(instB.isReady());
    REQUIRE(instA.id() != instB.id());
    REQUIRE(instA.asset().get() == sharedAsset.get());
    REQUIRE(instB.asset().get() == sharedAsset.get());

    // 3. Modifying A's Pose does not affect B
    const JointIndex lArm = instA.poseState().findJoint(CanonicalBones::LeftUpperArm);
    REQUIRE(lArm != kInvalidJointIndex);
    Transform armTx = instA.poseState().localTransform(lArm);
    armTx.rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3{0, 1, 0});
    REQUIRE(instA.poseState().setLocalTransform(lArm, armTx));
    REQUIRE(instA.poseState().evaluateModelPose());
    REQUIRE(instA.poseState().computeSkinMatrices());

    REQUIRE_THAT(instA.poseState().localTransform(lArm).rotation.w, WithinAbs(std::cos(glm::half_pi<float>() * 0.5f), 1e-5f));
    REQUIRE_THAT(instB.poseState().localTransform(lArm).rotation.w, WithinAbs(1.0f, 1e-5f));

    // 4 & 11. Modifying A's multi-mesh Morph weights does not affect B
    REQUIRE(instA.morphState().setMorphWeight("head.smile", 0.9f));
    REQUIRE(instA.morphState().setMorphWeight("teeth.smile", 0.75f));
    REQUIRE(instA.morphState().setExpressionWeight("happy", 0.85f));
    REQUIRE_THAT(*instA.morphState().morphWeight("head.smile"), WithinAbs(0.9f, 1e-6f));
    REQUIRE_THAT(*instB.morphState().morphWeight("head.smile"), WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(*instB.morphState().morphWeight("teeth.smile"), WithinAbs(0.1f, 1e-6f));
    REQUIRE_THAT(*instB.morphState().expressionWeight("happy"), WithinAbs(0.0f, 1e-6f));

    // 5. Modifying A's Appearance does not affect B or original AvatarAsset
    REQUIRE(instA.appearanceState().setItemVisible("jacket_01", false));
    REQUIRE(instA.appearanceState().setMaterialOverride("jacket_01", 0, 1, *sharedAsset));
    REQUIRE(*instA.appearanceState().isItemVisible("jacket_01") == false);
    REQUIRE(*instB.appearanceState().isItemVisible("jacket_01") == true);
    REQUIRE(sharedAsset->appearance.entries[0].visible == true);
    REQUIRE(sharedAsset->appearance.entries[0].materialOverrides.empty());

    // 6. Destroying A does not affect B
    instA.destroy();
    REQUIRE(instA.lifecycleState() == InstanceLifecycleState::Destroyed);
    REQUIRE_FALSE(instA.hasValidAsset());
    REQUIRE(instB.isReady());
    REQUIRE(instB.hasValidAsset());
    REQUIRE(instB.poseState().evaluateModelPose());
}

TEST_CASE("7. Invalid or null AvatarAsset properly reports error", "[runtime][lifecycle]") {
    std::string err;
    AvatarInstance nullInst = AvatarInstance::create(nullptr, &err);
    REQUIRE(nullInst.lifecycleState() == InstanceLifecycleState::Invalid);
    REQUIRE_FALSE(nullInst.isReady());
    REQUIRE_FALSE(err.empty());

    auto badAsset = makeSharedTestAsset();
    badAsset->meshes.clear(); // Invalid!
    err.clear();
    AvatarInstance badInst = AvatarInstance::create(badAsset, &err);
    REQUIRE(badInst.lifecycleState() == InstanceLifecycleState::Invalid);
    REQUIRE_FALSE(err.empty());
}

TEST_CASE("8-10. BindPose initialization, ReferencePose isolation, and missing Extended Rig capabilities", "[runtime][capabilities]") {
    const std::shared_ptr<const AvatarAsset> asset = makeSharedTestAsset();
    AvatarInstance inst = AvatarInstance::create(asset);
    REQUIRE(inst.isReady());

    // 8 & 9. Initialized to BindPose (skin matrices == Identity), unaffected by CanonicalReferencePose
    const JointIndex headIdx = inst.poseState().findJoint(CanonicalBones::Head);
    const glm::mat4 skinHead = inst.poseState().poseBuffer().skinMatrix(headIdx);
    REQUIRE_THAT(skinHead[0][0], WithinAbs(1.0f, 1e-5f));
    REQUIRE_THAT(skinHead[3][1], WithinAbs(0.0f, 1e-5f));

    // 10. Missing Extended Rig (no Jaw, no fingers, no eyes) still creates Ready instance with accurate capabilities
    const auto& caps = inst.capabilities();
    REQUIRE(caps.rig.hasCoreComplete);
    REQUIRE_FALSE(caps.rig.hasJaw);
    REQUIRE_FALSE(caps.rig.hasLeftFingers);
    REQUIRE_FALSE(caps.hasExtendedRig);
    REQUIRE(caps.hasMorphTargets);
    REQUIRE(caps.hasLogicalExpressions);
    REQUIRE(caps.hasSkinning);
    REQUIRE(caps.meshCount == 2);
    REQUIRE(caps.skinnedMeshCount == 1);
    REQUIRE(caps.staticMeshCount == 1);
    REQUIRE(caps.hasValidAppearance);
}

TEST_CASE("11-12. AvatarInstance move resets source ID and supports independent external Head/Body Skin Override", "[runtime][skin_override]") {
    auto mutableAsset = makeSharedTestAsset();
    mutableAsset->materials[0].semanticRole = MaterialSemanticRole::HeadSkin;
    mutableAsset->materials[1].semanticRole = MaterialSemanticRole::BodySkin;
    const std::shared_ptr<const AvatarAsset> sharedAsset = mutableAsset;

    AvatarInstance instA = AvatarInstance::create(sharedAsset);
    AvatarInstance instB = AvatarInstance::create(sharedAsset);
    const AvatarInstanceId origIdA = instA.id();

    // Move semantics reset source object identity
    AvatarInstance movedA = std::move(instA);
    REQUIRE(movedA.id() == origIdA);
    REQUIRE(movedA.isReady());
    REQUIRE(instA.id() == kInvalidAvatarInstanceId);
    REQUIRE(instA.lifecycleState() == InstanceLifecycleState::Uninitialized);

    // Instance A overrides Head Skin (material 0) and Body Skin (material 1) with EXTERNAL ResourceRefs
    RuntimeSkinOverride headSkin;
    headSkin.targetMaterialIndex = 0;
    headSkin.zone = SkinZone::Head;
    headSkin.baseColorTexture = ResourceRef{"ext_head_photo_albedo", "runtime/skins/user_head_2048.ktx2", 4096, std::string(64, 'c'), "image/ktx2"};
    headSkin.normalTexture = ResourceRef{"ext_head_photo_normal", "runtime/skins/user_head_nrm_2048.ktx2", 4096, std::string(64, 'd'), "image/ktx2"};
    headSkin.roughnessFactor = 0.55f;

    RuntimeSkinOverride bodySkin;
    bodySkin.targetMaterialIndex = 1;
    bodySkin.zone = SkinZone::Body;
    bodySkin.baseColorTexture = ResourceRef{"ext_body_albedo", "runtime/skins/body_tan_1024.ktx2", 2048, std::string(64, 'e'), "image/ktx2"};

    REQUIRE(movedA.appearanceState().setSkinOverride(headSkin, *sharedAsset));
    REQUIRE(movedA.appearanceState().setSkinOverride(bodySkin, *sharedAsset));

    // Verify A has overrides, B has none, and sharedAsset was NOT modified
    REQUIRE(movedA.appearanceState().skinOverrides().size() == 2);
    REQUIRE(movedA.appearanceState().findSkinOverride(0)->baseColorTexture->resourceId == "ext_head_photo_albedo");
    REQUIRE(movedA.appearanceState().findSkinOverride(1)->zone == SkinZone::Body);
    REQUIRE(instB.appearanceState().skinOverrides().empty());
    REQUIRE(sharedAsset->resources.empty());
    REQUIRE(sharedAsset->materials[0].baseColorTexture.resourceId.empty());

    // Out-of-range material index or empty ResourceRef rejected
    RuntimeSkinOverride badMat = headSkin;
    badMat.targetMaterialIndex = 99;
    REQUIRE_FALSE(movedA.appearanceState().setSkinOverride(badMat, *sharedAsset));

    RuntimeSkinOverride badTex = headSkin;
    badTex.baseColorTexture->uri.clear();
    REQUIRE_FALSE(movedA.appearanceState().setSkinOverride(badTex, *sharedAsset));

    // Clear Head Skin override leaves Body Skin intact
    REQUIRE(movedA.appearanceState().clearSkinOverride(0));
    REQUIRE(movedA.appearanceState().findSkinOverride(0) == nullptr);
    REQUIRE(movedA.appearanceState().findSkinOverride(1) != nullptr);
}

TEST_CASE("13. AvatarInstance move construction, move assignment, and shared_ptr release", "[runtime][move]") {
    const std::shared_ptr<const AvatarAsset> asset1 = makeSharedTestAsset();
    const std::shared_ptr<const AvatarAsset> asset2 = makeSharedTestAsset();
    REQUIRE(asset1.use_count() == 1);
    REQUIRE(asset2.use_count() == 1);

    AvatarInstance a = AvatarInstance::create(asset1);
    AvatarInstance b = AvatarInstance::create(asset2);
    const AvatarInstanceId idA = a.id();
    const AvatarInstanceId idB = b.id();
    REQUIRE(idA != idB);
    // 1 caller ref + 1 AvatarInstance::_asset + 1 RuntimePoseState::_asset = 3
    REQUIRE(asset1.use_count() == 3);
    REQUIRE(asset2.use_count() == 3);

    // Move-assign a into b: b's original asset2 refs must all be released!
    b = std::move(a);
    REQUIRE(b.id() == idA);
    REQUIRE(b.isReady());
    REQUIRE(b.asset().get() == asset1.get());
    REQUIRE(asset2.use_count() == 1); // asset2 fully released by target b
    REQUIRE(asset1.use_count() == 3);

    // Moved-from a must be reset and hold no asset reference
    REQUIRE(a.id() == kInvalidAvatarInstanceId);
    REQUIRE(a.lifecycleState() == InstanceLifecycleState::Uninitialized);
    REQUIRE(a.asset() == nullptr);
    REQUIRE_FALSE(a.isReady());
}

TEST_CASE("14. Dual-track AvatarOrigin capabilities, UI queries, and save data serialization", "[runtime][origin]") {
    SECTION("NativeMakeHuman enables all native morph sliders, skeleton, animation, and UI queries") {
        auto nativeAsset = makeSharedTestAsset();
        nativeAsset->origin = AvatarOrigin::NativeMakeHuman;
        nativeAsset->sourceProvenance.sourceFormat = "makehuman";
        nativeAsset->identity.assetVersion = "1.2.0";
        nativeAsset->identity.morphParamVersion = "2.1.0";
        nativeAsset->nativeManifest.manifestId = "mh_native_v1";
        nativeAsset->nativeManifest.topologyStandard = "makehuman-base-v1";
        nativeAsset->nativeManifest.skeletonStandard = "uvw-canonical-56";
        nativeAsset->nativeManifest.morphTargetSetVersion = "2.1.0";
        nativeAsset->nativeManifest.hasBodyMorphSliders = true;
        nativeAsset->nativeManifest.hasFaceMorphSliders = true;
        nativeAsset->nativeManifest.hasMuscleMorphSliders = true;

        AvatarInstance inst = AvatarInstance::create(nativeAsset);
        REQUIRE(inst.isReady());
        REQUIRE(inst.origin() == AvatarOrigin::NativeMakeHuman);
        REQUIRE(inst.avatarCapabilities().bodyMorphSliders);
        REQUIRE(inst.avatarCapabilities().faceMorphSliders);
        REQUIRE(inst.avatarCapabilities().muscleMorphSliders);
        REQUIRE(inst.avatarCapabilities().nativeSkeleton);
        REQUIRE(inst.avatarCapabilities().animationRetargeting);
        REQUIRE(inst.avatarCapabilities().expressionControls);

        REQUIRE(inst.canShowBodyMorphUI());
        REQUIRE(inst.canShowFaceMorphUI());
        REQUIRE(inst.canShowMuscleMorphUI());
        REQUIRE(inst.canShowExpressionUI());
        REQUIRE(inst.canUseAnimation());

        REQUIRE(inst.morphState().setMorphWeight("head.smile", 0.65f));
        REQUIRE(inst.morphState().setExpressionWeight("happy", 0.4f));

        const AvatarSaveData exported = inst.exportSaveData();
        REQUIRE(exported.origin == AvatarOrigin::NativeMakeHuman);
        REQUIRE(exported.assetVersion == "1.2.0");
        REQUIRE(exported.morphParamVersion == "2.1.0");
        REQUIRE_THAT(exported.morphWeights.at("head.smile"), WithinAbs(0.65f, 1e-5f));
        REQUIRE_THAT(exported.expressionWeights.at("happy"), WithinAbs(0.4f, 1e-5f));

        const std::string json = serializeAvatarSaveData(exported);
        AvatarSaveData restored;
        std::string parseErr;
        REQUIRE(deserializeAvatarSaveData(json, restored, &parseErr));
        REQUIRE(restored.origin == AvatarOrigin::NativeMakeHuman);
        REQUIRE(restored.assetVersion == "1.2.0");
        REQUIRE(restored.morphParamVersion == "2.1.0");
        REQUIRE_THAT(restored.morphWeights.at("head.smile"), WithinAbs(0.65f, 1e-5f));

        AvatarInstance inst2 = AvatarInstance::create(nativeAsset);
        REQUIRE(inst2.applySaveData(restored));
        REQUIRE_THAT(*inst2.morphState().morphWeight("head.smile"), WithinAbs(0.65f, 1e-5f));
        REQUIRE_THAT(*inst2.morphState().expressionWeight("happy"), WithinAbs(0.4f, 1e-5f));
    }

    SECTION("ImportedExternal with BlendShapes and bones never enables MakeHuman morph sliders") {
        auto vrmAsset = makeSharedTestAsset();
        vrmAsset->origin = AvatarOrigin::ImportedExternal;
        vrmAsset->sourceProvenance.sourceFormat = "vrm";
        // Even if morphTargets have Body category, ImportedExternal must NOT enable native sliders
        vrmAsset->morphTargets[0].category = MorphCategory::Body;

        AvatarInstance inst = AvatarInstance::create(vrmAsset);
        REQUIRE(inst.isReady());
        REQUIRE(inst.origin() == AvatarOrigin::ImportedExternal);
        REQUIRE_FALSE(inst.avatarCapabilities().bodyMorphSliders);
        REQUIRE_FALSE(inst.avatarCapabilities().faceMorphSliders);
        REQUIRE_FALSE(inst.avatarCapabilities().muscleMorphSliders);
        REQUIRE_FALSE(inst.avatarCapabilities().nativeSkeleton);
        REQUIRE(inst.avatarCapabilities().animationRetargeting);
        REQUIRE(inst.avatarCapabilities().expressionControls);

        REQUIRE_FALSE(inst.canShowBodyMorphUI());
        REQUIRE_FALSE(inst.canShowFaceMorphUI());
        REQUIRE_FALSE(inst.canShowMuscleMorphUI());
        REQUIRE(inst.canShowExpressionUI());
        REQUIRE(inst.canUseAnimation());

        AvatarSaveData wrongOriginSave;
        wrongOriginSave.origin = AvatarOrigin::NativeMakeHuman;
        wrongOriginSave.assetVersion = vrmAsset->identity.assetVersion;
        wrongOriginSave.morphParamVersion = vrmAsset->identity.morphParamVersion;
        std::string applyErr;
        REQUIRE_FALSE(inst.applySaveData(wrongOriginSave, &applyErr));
        REQUIRE_FALSE(applyErr.empty());
    }

    SECTION("ImportedExternal static OBJ without skeleton is non-animatable") {
        auto objAsset = std::make_shared<AvatarAsset>();
        objAsset->origin = AvatarOrigin::ImportedExternal;
        objAsset->sourceProvenance.sourceFormat = "obj";
        objAsset->identity.avatarUuid = "00000000-0000-4000-8000-0000000000dd";
        objAsset->identity.schemaVersion = "1.0.0";
        MaterialData mat;
        mat.name = "StaticMat";
        objAsset->materials.push_back(mat);
        objAsset->meshes.push_back(makeTriMesh("StaticMesh"));

        std::string err;
        AvatarInstance inst = AvatarInstance::create(objAsset, &err);
        REQUIRE(inst.isReady());
        REQUIRE_FALSE(inst.avatarCapabilities().nativeSkeleton);
        REQUIRE_FALSE(inst.avatarCapabilities().animationRetargeting);
        REQUIRE_FALSE(inst.avatarCapabilities().bodyMorphSliders);
        REQUIRE_FALSE(inst.canUseAnimation());
        REQUIRE_FALSE(inst.canShowBodyMorphUI());
    }

    SECTION("Invalid NativeMakeHuman missing manifest fails AvatarInstance::create") {
        auto fakeNative = makeSharedTestAsset();
        fakeNative->origin = AvatarOrigin::NativeMakeHuman;
        // Missing nativeManifest!
        std::string err;
        AvatarInstance inst = AvatarInstance::create(fakeNative, &err);
        REQUIRE(inst.lifecycleState() == InstanceLifecycleState::Invalid);
        REQUIRE_FALSE(inst.isReady());
        REQUIRE_FALSE(err.empty());
    }
}

TEST_CASE("15. RuntimeMorphEvaluator capability gating and MaterialSemanticRole skin protection", "[runtime][morph][skin]") {
    auto asset = makeSharedTestAsset();
    asset->origin = AvatarOrigin::NativeMakeHuman;
    asset->sourceProvenance.sourceFormat = "native";
    asset->nativeManifest.manifestId = "mh_eval_v1";
    asset->nativeManifest.topologyStandard = "makehuman-base-v1";
    asset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    asset->nativeManifest.morphTargetSetVersion = "1.0.0";
    asset->nativeManifest.hasBodyMorphSliders = true;
    asset->nativeManifest.hasFaceMorphSliders = true;
    asset->nativeManifest.hasMuscleMorphSliders = true;

    asset->materials[0].semanticRole = MaterialSemanticRole::HeadSkin;
    asset->materials[1].semanticRole = MaterialSemanticRole::Teeth;

    MorphTargetData bodyMorph;
    bodyMorph.morphId = "body.height";
    bodyMorph.name = "Body Height";
    bodyMorph.category = MorphCategory::Body;
    bodyMorph.meshIndex = 0;
    bodyMorph.positionDeltas = {{0, 0.1f, 0}, {0, 0.1f, 0}, {0, 0.1f, 0}};
    asset->morphTargets.push_back(bodyMorph);

    AvatarInstance nativeInst = AvatarInstance::create(asset);
    REQUIRE(nativeInst.isReady());
    REQUIRE(nativeInst.morphState().setMorphWeight("body.height", 0.5f));
    REQUIRE(nativeInst.morphState().setExpressionWeight("happy", 0.5f));

    MeshMorphDeltaBuffer deltas;
    REQUIRE(nativeInst.evaluateMorphDeltas(0, deltas));
    // head.smile (0.01 * 0.5) + body.height (0.1 * 0.5) = 0.055
    REQUIRE_THAT(deltas.positionDeltas[0].y, WithinAbs(0.055f, 1e-5f));

    // Skin override succeeds on HeadSkin, rejected on Teeth
    RuntimeSkinOverride headOv;
    headOv.targetMaterialIndex = 0;
    headOv.zone = SkinZone::Head;
    headOv.baseColorTexture = ResourceRef{"skin_h", "skins/head.png", 1024, std::string(64, 'a'), "image/png"};
    REQUIRE(nativeInst.appearanceState().setSkinOverride(headOv, *asset));

    RuntimeSkinOverride teethOv = headOv;
    teethOv.targetMaterialIndex = 1;
    REQUIRE_FALSE(nativeInst.appearanceState().setSkinOverride(teethOv, *asset));

    // Generic is not a fallback skin role: missing importer metadata must fail closed.
    auto unclassifiedAsset = makeSharedTestAsset();
    unclassifiedAsset->materials[0].semanticRole = MaterialSemanticRole::Generic;
    AvatarInstance unclassifiedInst = AvatarInstance::create(unclassifiedAsset);
    REQUIRE(unclassifiedInst.isReady());
    REQUIRE_FALSE(unclassifiedInst.appearanceState().setSkinOverride(headOv, *unclassifiedAsset));

    // HeadSkin and BodySkin are zone-specific and cannot be interchanged.
    auto zoneAsset = makeSharedTestAsset();
    zoneAsset->materials[0].semanticRole = MaterialSemanticRole::HeadSkin;
    zoneAsset->materials[1].semanticRole = MaterialSemanticRole::BodySkin;
    AvatarInstance zoneInst = AvatarInstance::create(zoneAsset);
    REQUIRE(zoneInst.isReady());
    RuntimeSkinOverride wrongHeadTarget = headOv;
    wrongHeadTarget.targetMaterialIndex = 1;
    REQUIRE_FALSE(zoneInst.appearanceState().setSkinOverride(wrongHeadTarget, *zoneAsset));
    RuntimeSkinOverride wrongBodyZone = headOv;
    wrongBodyZone.zone = SkinZone::Body;
    REQUIRE_FALSE(zoneInst.appearanceState().setSkinOverride(wrongBodyZone, *zoneAsset));

    // ImportedExternal ignores Body morph deltas even if present in asset
    auto extAsset = makeSharedTestAsset();
    extAsset->origin = AvatarOrigin::ImportedExternal;
    extAsset->sourceProvenance.sourceFormat = "vrm";
    extAsset->morphTargets.push_back(bodyMorph);
    AvatarInstance extInst = AvatarInstance::create(extAsset);
    REQUIRE(extInst.isReady());
    REQUIRE(extInst.morphState().setMorphWeight("body.height", 1.0f));
    REQUIRE(extInst.morphState().setExpressionWeight("happy", 0.5f));

    MeshMorphDeltaBuffer extDeltas;
    REQUIRE(extInst.evaluateMorphDeltas(0, extDeltas));
    REQUIRE_THAT(extDeltas.positionDeltas[0].y, WithinAbs(0.005f, 1e-5f));
}

TEST_CASE("16. AnimationClip and AnimationPlayer drive NativeMakeHuman and ImportedExternal rigs", "[runtime][animation]") {
    auto clip = std::make_shared<AnimationClip>();
    clip->clipId = "anim.wave";
    clip->displayName = "Wave";
    clip->durationSeconds = 1.0f;

    BoneTrack armTrack;
    armTrack.targetBoneId = CanonicalBones::LeftUpperArm;
    armTrack.rotations = {
        {0.0f, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}},
        {1.0f, glm::angleAxis(glm::half_pi<float>(), glm::vec3{0.0f, 0.0f, 1.0f})},
    };
    clip->tracks.push_back(armTrack);

    // 1. NativeMakeHuman plays the clip and interpolates at t = 0.5s (45 deg)
    auto nativeAsset = makeSharedTestAsset();
    nativeAsset->origin = AvatarOrigin::NativeMakeHuman;
    nativeAsset->sourceProvenance.sourceFormat = "native";
    nativeAsset->nativeManifest.manifestId = "mh_anim_v1";
    nativeAsset->nativeManifest.topologyStandard = "makehuman-base-v1";
    nativeAsset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    nativeAsset->nativeManifest.morphTargetSetVersion = "1.0.0";

    AvatarInstance nativeInst = AvatarInstance::create(nativeAsset);
    REQUIRE(nativeInst.canUseAnimation());

    AnimationPlayer player;
    player.setClip(clip, false);
    player.play();
    REQUIRE(player.update(0.5f, nativeInst));

    const JointIndex lArm = nativeInst.poseState().findJoint(CanonicalBones::LeftUpperArm);
    REQUIRE(lArm != kInvalidJointIndex);
    const glm::quat expectedHalf = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3{0.0f, 0.0f, 1.0f});
    REQUIRE_THAT(nativeInst.poseState().localTransform(lArm).rotation.z, WithinAbs(expectedHalf.z, 1e-4f));
    REQUIRE_THAT(nativeInst.poseState().localTransform(lArm).rotation.w, WithinAbs(expectedHalf.w, 1e-4f));

    // Skin matrix for rotated LeftUpperArm is no longer Identity
    const glm::mat4 skinMat = nativeInst.poseState().poseBuffer().skinMatrix(lArm);
    REQUIRE(std::abs(skinMat[0][0] - 1.0f) > 0.1f);

    // 2. ImportedExternal rigged VRM plays the exact same Canonical BoneID clip
    auto vrmAsset = makeSharedTestAsset();
    vrmAsset->origin = AvatarOrigin::ImportedExternal;
    vrmAsset->sourceProvenance.sourceFormat = "vrm";
    AvatarInstance vrmInst = AvatarInstance::create(vrmAsset);
    REQUIRE(vrmInst.canUseAnimation());

    AnimationPlayer vrmPlayer;
    vrmPlayer.setClip(clip, true);
    vrmPlayer.play();
    REQUIRE(vrmPlayer.update(1.5f, vrmInst)); // wraps to t = 0.5s
    REQUIRE_THAT(vrmInst.poseState().localTransform(lArm).rotation.z, WithinAbs(expectedHalf.z, 1e-4f));

    // 3. Static OBJ without skeleton safely rejects animation
    auto objAsset = std::make_shared<AvatarAsset>();
    objAsset->origin = AvatarOrigin::ImportedExternal;
    objAsset->sourceProvenance.sourceFormat = "obj";
    objAsset->identity.avatarUuid = "00000000-0000-4000-8000-0000000000ee";
    objAsset->identity.schemaVersion = "1.0.0";
    MaterialData mat;
    mat.name = "StaticMat";
    objAsset->materials.push_back(mat);
    objAsset->meshes.push_back(makeTriMesh("StaticObj"));

    AvatarInstance objInst = AvatarInstance::create(objAsset);
    REQUIRE(objInst.isReady());
    REQUIRE_FALSE(objInst.canUseAnimation());
    REQUIRE_FALSE(player.update(0.1f, objInst));
}

TEST_CASE("17. ClothingFitEvaluator adapts clothing vertices to morphed NativeMakeHuman body", "[runtime][clothing]") {
    auto asset = makeSharedTestAsset();
    asset->origin = AvatarOrigin::NativeMakeHuman;
    asset->sourceProvenance.sourceFormat = "native";
    asset->nativeManifest.manifestId = "mh_cloth_v1";
    asset->nativeManifest.topologyStandard = "makehuman-base-v1";
    asset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    asset->nativeManifest.morphTargetSetVersion = "1.0.0";
    asset->nativeManifest.hasBodyMorphSliders = true;
    asset->nativeManifest.hasFaceMorphSliders = true;
    asset->nativeManifest.hasMuscleMorphSliders = true;

    // Mesh 2 = JacketMesh fitted to Mesh 0 (Body/Head triangle)
    asset->meshes.push_back(makeTriMesh("JacketMesh"));

    MorphTargetData bodyChest;
    bodyChest.morphId = "body.chest";
    bodyChest.name = "Body Chest";
    bodyChest.category = MorphCategory::Body;
    bodyChest.meshIndex = 0;
    bodyChest.positionDeltas = {{0, 0, 0.1f}, {0, 0, 0.1f}, {0, 0, 0.1f}};
    asset->morphTargets.push_back(bodyChest);

    // A garment-local Shape Key is evaluated after body-surface fitting, once.
    MorphTargetData jacketEase;
    jacketEase.morphId = "clothing.jacket.ease";
    jacketEase.name = "Jacket Ease";
    jacketEase.category = MorphCategory::Body;
    jacketEase.meshIndex = 2;
    jacketEase.positionDeltas = {{0.04f, 0.0f, 0.0f}, {0.04f, 0.0f, 0.0f}, {0.04f, 0.0f, 0.0f}};
    asset->morphTargets.push_back(jacketEase);

    ClothingFitBinding fit;
    fit.clothingMeshIndex = 2;
    fit.bodyMeshIndex = 0;
    fit.vertexFits = {
        ClothingVertexFit{{0, 1, 2}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.02f}},
        ClothingVertexFit{{0, 1, 2}, {0.5f, 0.5f, 0.0f}, {0.0f, 0.0f, 0.02f}},
        ClothingVertexFit{{0, 1, 2}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.02f}},
    };
    asset->appearance.entries[0].meshIndices = {2};
    asset->appearance.entries[0].clothingFits.push_back(fit);

    AvatarInstance inst = AvatarInstance::create(asset);
    REQUIRE(inst.isReady());
    REQUIRE(inst.morphState().setMorphWeight("body.chest", 0.5f));
    REQUIRE(inst.morphState().setMorphWeight("clothing.jacket.ease", 0.5f));

    std::vector<glm::vec3> fittedPos;
    REQUIRE(inst.evaluateClothingPositions("jacket_01", 0, fittedPos));
    REQUIRE(fittedPos.size() == 3);
    // Body vertex 0 moves +0.05 in Z (0.5 * 0.1) + 0.02 normalOffset = 0.07
    REQUIRE_THAT(fittedPos[0].z, WithinAbs(0.07f, 1e-5f));
    // Vertex 1 is midpoint of body v0 (0,0,0) and v1 (1,0,0) -> x = 0.5, z = 0.07
    REQUIRE_THAT(fittedPos[1].x, WithinAbs(0.5f, 1e-5f));
    REQUIRE_THAT(fittedPos[1].z, WithinAbs(0.07f, 1e-5f));

    DeformedMeshBuffers deformedJacket;
    REQUIRE(inst.evaluateClothingDeformedMesh("jacket_01", 0, deformedJacket));
    REQUIRE(deformedJacket.positions.size() == 3);
    // Garment-local +0.02 X is added after the body-fit result; body morph is not reapplied.
    REQUIRE_THAT(deformedJacket.positions[0].x, WithinAbs(0.02f, 1e-5f));
    REQUIRE_THAT(deformedJacket.positions[0].z, WithinAbs(0.07f, 1e-5f));

    // MHCLO scale references affect only the source offset, using morphed body spans.
    auto& scaleBinding = asset->appearance.entries[0].clothingFits[0];
    scaleBinding.hasMhcloScaleReferences = true;
    // Rotate the base triangle into the YZ plane. MHCLO offsets must stay
    // object-space aligned rather than following the triangle's tangent frame.
    asset->meshes[0].positions = {{0, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    asset->meshes[0].recomputeBoundingBox();
    scaleBinding.mhcloScaleReferences[0] = ClothingAxisScaleReference{{0, 1}, 1.0f, 0u};
    scaleBinding.mhcloScaleReferences[1] = ClothingAxisScaleReference{{0, 1}, 1.0f, 1u};
    scaleBinding.mhcloScaleReferences[2] = ClothingAxisScaleReference{{0, 2}, 1.0f, 2u};
    for (auto& vertexFit : scaleBinding.vertexFits) {
        vertexFit.normalOffset = {0.0f, 0.0f, 0.0f};
        vertexFit.hasMhcloSourceOffset = true;
        vertexFit.mhcloSourceOffset = {0.1f, 0.2f, 0.3f};
    }
    MeshMorphDeltaBuffer noBodyMorph;
    noBodyMorph.positionDeltas.assign(asset->meshes[0].vertexCount(), glm::vec3{0.0f});
    std::vector<glm::vec3> scaledPositions;
    REQUIRE(ClothingFitEvaluator::evaluateClothingMesh(*asset, scaleBinding, &noBodyMorph, scaledPositions));
    REQUIRE_THAT(scaledPositions[0].x, WithinAbs(0.0f, 1e-5f));
    REQUIRE_THAT(scaledPositions[0].y, WithinAbs(0.2f, 1e-5f));
    REQUIRE_THAT(scaledPositions[0].z, WithinAbs(0.3f, 1e-5f));

    // A body Morph that expands the X reference span changes only the X offset factor.
    noBodyMorph.positionDeltas[1] = {0.5f, 0.0f, 0.0f};
    REQUIRE(ClothingFitEvaluator::evaluateClothingMesh(*asset, scaleBinding, &noBodyMorph, scaledPositions));
    REQUIRE_THAT(scaledPositions[0].x, WithinAbs(0.05f, 1e-5f));
    REQUIRE_THAT(scaledPositions[0].y, WithinAbs(0.2f, 1e-5f));
    REQUIRE_THAT(scaledPositions[0].z, WithinAbs(0.3f, 1e-5f));

    // MHCLO files without scale records still use direct object-space offsets (unit scale).
    scaleBinding.hasMhcloScaleReferences = false;
    noBodyMorph.positionDeltas.assign(asset->meshes[0].vertexCount(), glm::vec3{0.0f});
    REQUIRE(ClothingFitEvaluator::evaluateClothingMesh(*asset, scaleBinding, &noBodyMorph, scaledPositions));
    REQUIRE_THAT(scaledPositions[0].x, WithinAbs(0.1f, 1e-5f));
    REQUIRE_THAT(scaledPositions[0].y, WithinAbs(0.2f, 1e-5f));
    REQUIRE_THAT(scaledPositions[0].z, WithinAbs(0.3f, 1e-5f));

    // Malformed scale metadata is rejected before replacing caller-visible output.
    scaleBinding.hasMhcloScaleReferences = true;
    scaleBinding.mhcloScaleReferences[2].coordinateAxis = 1u;
    scaledPositions = {{9.0f, 8.0f, 7.0f}};
    REQUIRE_FALSE(ClothingFitEvaluator::evaluateClothingMesh(*asset, scaleBinding, &noBodyMorph, scaledPositions));
    REQUIRE(scaledPositions.size() == 1);
    REQUIRE_THAT(scaledPositions[0].x, WithinAbs(9.0f, 1e-6f));
    REQUIRE_THAT(scaledPositions[0].y, WithinAbs(8.0f, 1e-6f));
    REQUIRE_THAT(scaledPositions[0].z, WithinAbs(7.0f, 1e-6f));
}

TEST_CASE("RuntimeMeshDeformer preserves output streams when skinning fails mid-mesh", "[runtime][deformation][regression]") {
    auto asset = makeSharedTestAsset();
    REQUIRE_FALSE(asset->skinning.empty());
    REQUIRE(asset->skinning[0].vertexInfluenceOffsets.size() == 4);

    // Force vertex 1 to have no influences. Vertex 0 is evaluated first, so this
    // exercises rollback after the temporary output has already received data.
    asset->skinning[0].vertexInfluenceOffsets[2] =
        asset->skinning[0].vertexInfluenceOffsets[1];

    std::vector<glm::mat4> skinMatrices(
        asset->deformSkeleton.jointCount(), glm::mat4{1.0f});
    MeshMorphDeltaBuffer deltas;
    DeformedMeshBuffers output;
    output.positions = {{9.0f, 8.0f, 7.0f}};
    output.normals = {{6.0f, 5.0f, 4.0f}};
    output.tangents = {{3.0f, 2.0f, 1.0f, -1.0f}};

    REQUIRE_FALSE(RuntimeMeshDeformer::evaluate(*asset, 0, skinMatrices, deltas, output));
    REQUIRE(output.positions.size() == 1);
    REQUIRE(output.normals.size() == 1);
    REQUIRE(output.tangents.size() == 1);
    REQUIRE(output.positions[0].x == 9.0f);
    REQUIRE(output.positions[0].y == 8.0f);
    REQUIRE(output.positions[0].z == 7.0f);
    REQUIRE(output.normals[0].x == 6.0f);
    REQUIRE(output.normals[0].y == 5.0f);
    REQUIRE(output.normals[0].z == 4.0f);
    REQUIRE(output.tangents[0].x == 3.0f);
    REQUIRE(output.tangents[0].y == 2.0f);
    REQUIRE(output.tangents[0].z == 1.0f);
    REQUIRE(output.tangents[0].w == -1.0f);
}

TEST_CASE("ClothingFitEvaluator preserves caller output when a fit fails", "[runtime][clothing][regression]") {
    auto asset = makeSharedTestAsset();
    asset->meshes.push_back(makeTriMesh("JacketMesh"));

    ClothingFitBinding fit;
    fit.clothingMeshIndex = 2;
    fit.bodyMeshIndex = 0;
    fit.vertexFits = {
        ClothingVertexFit{{0, 1, 2}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.02f}},
        ClothingVertexFit{{0, 1, 2}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.02f}},
        ClothingVertexFit{{0, 1, 2}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.02f}},
    };

    MeshMorphDeltaBuffer bodyDeltas;
    bodyDeltas.positionDeltas.resize(3);
    const glm::vec3 sentinel{9.0f, 8.0f, 7.0f};
    std::vector<glm::vec3> output{sentinel};

    // A late non-finite offset must not expose the earlier vertices already evaluated.
    fit.vertexFits[1].normalOffset.x = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_FALSE(ClothingFitEvaluator::evaluateClothingMesh(*asset, fit, &bodyDeltas, output));
    REQUIRE(output.size() == 1);
    REQUIRE(output[0].x == sentinel.x);
    REQUIRE(output[0].y == sentinel.y);
    REQUIRE(output[0].z == sentinel.z);

    fit.vertexFits[1].normalOffset = {0.0f, 0.0f, 0.02f};
    fit.vertexFits[1].bodyVertexIndices[2] = 99;
    REQUIRE_FALSE(ClothingFitEvaluator::evaluateClothingMesh(*asset, fit, &bodyDeltas, output));
    REQUIRE(output.size() == 1);
    REQUIRE(output[0].x == sentinel.x);
    REQUIRE(output[0].y == sentinel.y);
    REQUIRE(output[0].z == sentinel.z);

    fit.vertexFits[1].bodyVertexIndices[2] = 2;
    REQUIRE(ClothingFitEvaluator::evaluateClothingMesh(*asset, fit, &bodyDeltas, output));
    REQUIRE(output.size() == 3);
}

TEST_CASE("18. FacialAnimator blink, EyeGaze clamping, LipSync Visemes, and Jaw/Eye bone driving", "[runtime][facial]") {
    auto asset = makeSharedTestAsset();
    asset->origin = AvatarOrigin::NativeMakeHuman;
    asset->sourceProvenance.sourceFormat = "native";
    asset->nativeManifest.manifestId = "mh_face_v1";
    asset->nativeManifest.topologyStandard = "makehuman-base-v1";
    asset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    asset->nativeManifest.morphTargetSetVersion = "1.0.0";
    asset->nativeManifest.hasFaceMorphSliders = true;

    // Add LeftEye, RightEye, Jaw to deformSkeleton + bindPose + canonicalRig
    const JointIndex head = asset->canonicalRig.findJoint(CanonicalBones::Head);
    const JointIndex lEye = asset->deformSkeleton.addJoint("LeftEye", head, Transform{{0.03f, 0.08f, 0.08f}});
    const JointIndex rEye = asset->deformSkeleton.addJoint("RightEye", head, Transform{{-0.03f, 0.08f, 0.08f}});
    const JointIndex jaw = asset->deformSkeleton.addJoint("Jaw", head, Transform{{0.0f, 0.02f, 0.04f}});
    asset->canonicalRig.bind(CanonicalBones::LeftEye, lEye);
    asset->canonicalRig.bind(CanonicalBones::RightEye, rEye);
    asset->canonicalRig.bind(CanonicalBones::Jaw, jaw);
    REQUIRE(asset->bindPose.buildFromSkeleton(asset->deformSkeleton));

    // Add blink_left, blink_right, viseme.aa expressions
    LogicalExpression blinkL;
    blinkL.expressionId = "blink_left";
    blinkL.bindings = {{"head.smile", 1.0f}};
    LogicalExpression blinkR;
    blinkR.expressionId = "blink_right";
    blinkR.bindings = {{"head.smile", 1.0f}};
    LogicalExpression visAa;
    visAa.expressionId = "viseme.aa";
    visAa.bindings = {{"teeth.smile", 1.0f}};
    asset->expressions.push_back(blinkL);
    asset->expressions.push_back(blinkR);
    asset->expressions.push_back(visAa);

    AvatarInstance inst = AvatarInstance::create(asset);
    REQUIRE(inst.isReady());
    REQUIRE(inst.capabilities().rig.hasEyes);
    REQUIRE(inst.capabilities().rig.hasJaw);

    FacialAnimator facial;
    facial.blink().triggerBlink();
    // Extreme look direction should clamp to Pitch +/-20 deg, Yaw +/-30 deg
    facial.eyeGaze().setLookDirection(glm::vec3{10.0f, 10.0f, 0.1f});
    facial.lipSync().setTargetViseme(Viseme::Aa, 1.0f);
    facial.setMoodExpression("happy", 1.0f, true);

    for (int step = 0; step < 30; ++step) {
        facial.update(0.002f, inst); // total 60ms -> mid-blink, eyes & jaw approaching target
    }

    // Blink active at 60ms (~33% of 180ms blink duration -> near peak)
    REQUIRE(*inst.morphState().expressionWeight("blink_left") > 0.8f);
    REQUIRE(*inst.morphState().expressionWeight("blink_right") > 0.8f);

    // Viseme Aa active and Jaw bone rotated open
    REQUIRE(*inst.morphState().expressionWeight("viseme.aa") > 0.5f);
    REQUIRE(facial.lipSync().jawOpenRadians() > 0.05f);
    REQUIRE(inst.poseState().localTransform(jaw).rotation.x > 0.01f);

    // Mood expression attenuated while speaking
    REQUIRE(*inst.morphState().expressionWeight("happy") < 0.7f);

    // Eye gaze clamped within physiological limits (<= 20 deg pitch, <= 30 deg yaw)
    REQUIRE(facial.eyeGaze().currentPitchRadians() <= glm::radians(20.0f) + 1e-4f);
    REQUIRE(facial.eyeGaze().currentYawRadians() <= glm::radians(30.0f) + 1e-4f);
    REQUIRE(std::abs(inst.poseState().localTransform(lEye).rotation.w) < 1.0f);
}

TEST_CASE("19. Standalone SL-style SkinPackage parses MakeSkinStudio JSON, applies HeadSkin/BodySkin, and persists activeSkinId", "[runtime][skin_package]") {
    const std::string skinJson = R"({
      "format": "uvw-skin-override-v1",
      "layout": "two-part",
      "skinId": "mkt_skin_natural_f01",
      "displayName": "Natural Female 01",
      "targetTopology": "makehuman-hm08-v1",
      "targetSourceTopology": "hm08",
      "targetSourceTopologyVersion": "1.0",
      "zones": {
        "HeadSkin": { "baseColorUri": "skins/f01/skin_head_2048.png", "sha256": "aaaa", "mediaType": "image/png", "texCoordSet": 1 },
        "BodySkin": { "baseColorUri": "skins/f01/skin_body_2048.png", "sha256": "bbbb", "texCoordSet": 2 }
      }
    })";

    SkinPackageManifest skin;
    std::string err;
    REQUIRE(parseSkinPackageJson(skinJson, skin, &err));
    REQUIRE(skin.skinId == "mkt_skin_natural_f01");
    REQUIRE(skin.headSkin.has_value());
    REQUIRE(skin.bodySkin.has_value());
    REQUIRE(skin.targetSourceTopology == "hm08");
    REQUIRE(skin.targetSourceTopologyVersion == "1.0");
    REQUIRE(skin.headSkin->texCoordSet == 1u);
    REQUIRE(skin.headSkin->baseColorMediaType == "image/png");
    REQUIRE(skin.bodySkin->texCoordSet == 2u);
    SkinPackageManifest skinRoundTrip;
    REQUIRE(parseSkinPackageJson(serializeSkinPackageJson(skin), skinRoundTrip, &err));
    REQUIRE(skinRoundTrip.targetSourceTopology == "hm08");
    REQUIRE(skinRoundTrip.targetSourceTopologyVersion == "1.0");
    REQUIRE(skinRoundTrip.headSkin->texCoordSet == 1u);
    REQUIRE(skinRoundTrip.headSkin->baseColorMediaType == "image/png");
    REQUIRE(skinRoundTrip.bodySkin->texCoordSet == 2u);

    auto bodyAsset = makeSharedTestAsset();
    bodyAsset->origin = AvatarOrigin::NativeMakeHuman;
    bodyAsset->sourceProvenance.sourceFormat = "native";
    bodyAsset->nativeManifest.manifestId = "mh_base_f_v1";
    bodyAsset->nativeManifest.topologyStandard = "makehuman-hm08-v1";
    bodyAsset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    bodyAsset->nativeManifest.morphTargetSetVersion = "1.0.0";

    bodyAsset->materials[0].semanticRole = MaterialSemanticRole::HeadSkin;
    bodyAsset->materials[1].semanticRole = MaterialSemanticRole::BodySkin;
    bodyAsset->meshes[0].sourceTopologyId = "hm08";
    bodyAsset->meshes[0].sourceTopologyVersion = "1.0";
    bodyAsset->meshes[0].texCoords1 = {{0,0},{1,0},{0,1}};
    bodyAsset->meshes[0].submeshes[0].materialIndex = 0;
    bodyAsset->meshes[1].sourceTopologyId = "hm08";
    bodyAsset->meshes[1].sourceTopologyVersion = "1.0";
    bodyAsset->meshes[1].texCoords2 = {{0,0},{1,0},{0,1}};
    bodyAsset->meshes[1].submeshes[0].materialIndex = 1;
    MaterialData teethMat;
    teethMat.name = "Teeth";
    teethMat.semanticRole = MaterialSemanticRole::Teeth;
    bodyAsset->materials.push_back(teethMat);

    AvatarInstance inst = AvatarInstance::create(bodyAsset);
    REQUIRE(inst.isReady());
    REQUIRE(applySkinPackage(skin, inst, &err));
    REQUIRE(inst.appearanceState().skinOverrides().size() == 2);
    REQUIRE(inst.appearanceState().findSkinOverride(0)->baseColorTexture->uri == "skins/f01/skin_head_2048.png");
    REQUIRE(inst.appearanceState().findSkinOverride(1)->baseColorTexture->uri == "skins/f01/skin_body_2048.png");
    REQUIRE(inst.appearanceState().findSkinOverride(2) == nullptr); // Teeth untouched

    // A package must not silently select the first of multiple HeadSkin slots.
    auto ambiguousAsset = std::make_shared<AvatarAsset>(*bodyAsset);
    ambiguousAsset->materials.push_back(ambiguousAsset->materials[0]);
    AvatarInstance ambiguousInstance = AvatarInstance::create(ambiguousAsset);
    REQUIRE(ambiguousInstance.isReady());
    REQUIRE_FALSE(applySkinPackage(skin, ambiguousInstance, &err));

    // Topology mismatch rejected
    SkinPackageManifest wrongTopo = skin;
    wrongTopo.targetTopology = "other-mesh-v2";
    REQUIRE_FALSE(applySkinPackage(wrongTopo, inst, &err));
    SkinPackageManifest wrongSourceTopo = skin;
    wrongSourceTopo.targetTopology.clear();
    wrongSourceTopo.targetSourceTopology = "hm09";
    REQUIRE_FALSE(applySkinPackage(wrongSourceTopo, inst, &err));
    SkinPackageManifest wrongSourceVersion = skin;
    wrongSourceVersion.targetTopology.clear();
    wrongSourceVersion.targetSourceTopologyVersion = "2.0";
    REQUIRE_FALSE(applySkinPackage(wrongSourceVersion, inst, &err));

    // SaveData preserves activeSkinId
    AvatarSaveData save = inst.exportSaveData();
    save.activeSkinId = skin.skinId;
    const std::string saveJson = serializeAvatarSaveData(save);
    AvatarSaveData loaded;
    REQUIRE(deserializeAvatarSaveData(saveJson, loaded, &err));
    REQUIRE(loaded.activeSkinId == "mkt_skin_natural_f01");
}

TEST_CASE("20. Export imported skin textures from AvatarInstance to standalone SkinPackage file and reload", "[runtime][skin_package]") {
    auto bodyAsset = makeSharedTestAsset();
    bodyAsset->origin = AvatarOrigin::NativeMakeHuman;
    bodyAsset->sourceProvenance.sourceFormat = "native";
    bodyAsset->nativeManifest.manifestId = "mh_base_m_v1";
    bodyAsset->nativeManifest.topologyStandard = "makehuman-hm08-v1";
    bodyAsset->nativeManifest.skeletonStandard = "uvw-canonical-56";
    bodyAsset->nativeManifest.morphTargetSetVersion = "1.0.0";
    bodyAsset->materials[0].semanticRole = MaterialSemanticRole::HeadSkin;
    bodyAsset->materials[1].semanticRole = MaterialSemanticRole::BodySkin;

    AvatarInstance creatorInst = AvatarInstance::create(bodyAsset);
    REQUIRE(creatorInst.isReady());

    RuntimeSkinOverride headOv;
    headOv.targetMaterialIndex = 0;
    headOv.zone = SkinZone::Head;
    headOv.baseColorTexture = ResourceRef{"imp_head", "imported/my_head.png", 2048, std::string(64, '1'), "image/png"};
    headOv.normalTexture = ResourceRef{"imp_head_n", "imported/my_head_nrm.png", 2048, std::string(64, '2'), "image/png"};
    REQUIRE(creatorInst.appearanceState().setSkinOverride(headOv, *bodyAsset));

    RuntimeSkinOverride bodyOv;
    bodyOv.targetMaterialIndex = 1;
    bodyOv.zone = SkinZone::Body;
    bodyOv.baseColorTexture = ResourceRef{"imp_body", "imported/my_body.png", 2048, std::string(64, '3'), "image/png"};
    REQUIRE(creatorInst.appearanceState().setSkinOverride(bodyOv, *bodyAsset));

    SkinPackageManifest exported;
    std::string err;
    REQUIRE(exportSkinPackageFromInstance(
        creatorInst, "mkt_custom_skin_01", "My Custom Skin", "CreatorA", exported, &err));
    REQUIRE(exported.targetTopology == "makehuman-hm08-v1");
    REQUIRE(exported.headSkin->baseColorUri == "imported/my_head.png");
    REQUIRE(exported.headSkin->normalUri == "imported/my_head_nrm.png");
    REQUIRE(exported.bodySkin->baseColorUri == "imported/my_body.png");

    const std::filesystem::path skinFile = std::filesystem::temp_directory_path() / "uvw_test_exported_skin.json";
    REQUIRE(saveSkinPackageToFile(skinFile, exported, &err));

    SkinPackageManifest reloaded;
    REQUIRE(loadSkinPackageFromFile(skinFile, reloaded, &err));
    std::error_code ec;
    std::filesystem::remove(skinFile, ec);

    AvatarInstance buyerInst = AvatarInstance::create(bodyAsset);
    REQUIRE(applySkinPackage(reloaded, buyerInst, &err));
    REQUIRE(buyerInst.appearanceState().findSkinOverride(0)->baseColorTexture->uri == "imported/my_head.png");
    REQUIRE(buyerInst.appearanceState().findSkinOverride(0)->normalTexture->uri == "imported/my_head_nrm.png");
    REQUIRE(buyerInst.appearanceState().findSkinOverride(1)->baseColorTexture->uri == "imported/my_body.png");
}

TEST_CASE("21. Canonical animation graph evaluates BoneID tracks into AvatarInstance PoseBuffer", "[runtime][animation_graph]") {
    auto asset = makeSharedTestAsset();
    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());
    REQUIRE(instance.canUseAnimation());

    auto clipA = std::make_shared<AnimationClip>();
    clipA->clipId = "graph_a";
    clipA->durationSeconds = 1.0f;
    BoneTrack trackA;
    trackA.targetBoneId = CanonicalBones::LeftUpperArm;
    trackA.translations = {
        {0.0f, glm::vec3{0.2f, 0.3f, 0.0f}},
        {1.0f, glm::vec3{0.4f, 0.3f, 0.0f}}
    };
    clipA->tracks.push_back(trackA);

    auto clipB = std::make_shared<AnimationClip>();
    clipB->clipId = "graph_b";
    clipB->durationSeconds = 1.0f;
    BoneTrack trackB;
    trackB.targetBoneId = CanonicalBones::LeftUpperArm;
    trackB.translations = {
        {0.0f, glm::vec3{0.6f, 0.3f, 0.0f}},
        {1.0f, glm::vec3{0.6f, 0.3f, 0.0f}}
    };
    clipB->tracks.push_back(trackB);

    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Clip, 1},
        {3, AnimationGraphNodeKind::Blend, 0, 1, 2, 0.25f},
        {4, AnimationGraphNodeKind::Output, 0, 3}
    };
    graph.outputNode = 4;

    AnimationGraphPlayer player;
    REQUIRE(player.setGraph(graph, {clipA, clipB}, false));
    REQUIRE(player.isConfigured());
    player.setTime(0.5f);

    const JointIndex leftArm = instance.poseState().findJoint(CanonicalBones::LeftUpperArm);
    const JointIndex rightArm = instance.poseState().findJoint(CanonicalBones::RightUpperArm);
    REQUIRE(leftArm != kInvalidJointIndex);
    REQUIRE(rightArm != kInvalidJointIndex);

    // A stale runtime pose must not leak into channels omitted by the graph.
    Transform stale = instance.poseState().localTransform(leftArm);
    stale.translation.x = 99.0f;
    REQUIRE(instance.poseState().setLocalTransform(leftArm, stale));
    stale = instance.poseState().localTransform(rightArm);
    stale.translation.x = 99.0f;
    REQUIRE(instance.poseState().setLocalTransform(rightArm, stale));

    REQUIRE(player.evaluateCurrentPose(instance));
    REQUIRE_THAT(instance.poseState().localTransform(leftArm).translation.x, WithinAbs(0.375f, 1e-5f));
    REQUIRE_THAT(instance.poseState().localTransform(leftArm).translation.y, WithinAbs(0.3f, 1e-5f));
    REQUIRE_THAT(instance.poseState().localTransform(rightArm).translation.x, WithinAbs(-0.2f, 1e-5f));
    REQUIRE(instance.poseState().computeSkinMatrices());
}

TEST_CASE("22. Canonical animation graph rejects invalid graphs without replacing active configuration", "[runtime][animation_graph]") {
    auto asset = makeSharedTestAsset();
    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());

    auto clip = std::make_shared<AnimationClip>();
    clip->clipId = "single";
    clip->durationSeconds = 1.0f;
    BoneTrack track;
    track.targetBoneId = CanonicalBones::Head;
    track.rotations = {
        {0.0f, glm::quat{1.0f, 0.0f, 0.0f, 0.0f}},
        {1.0f, glm::angleAxis(glm::radians(30.0f), glm::vec3{0.0f, 0.0f, 1.0f})}
    };
    clip->tracks.push_back(track);

    AnimationGraph valid;
    valid.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Output, 0, 1}
    };
    valid.outputNode = 2;

    AnimationGraphPlayer player;
    REQUIRE(player.setGraph(valid, {clip}, false));

    AnimationGraph invalid = valid;
    invalid.nodes[1].inputA = 99;
    REQUIRE_FALSE(player.setGraph(invalid, {clip}, false));
    REQUIRE(player.isConfigured());

    player.setTime(0.5f);
    REQUIRE(player.evaluateCurrentPose(instance));
    const JointIndex head = instance.poseState().findJoint(CanonicalBones::Head);
    REQUIRE(head != kInvalidJointIndex);
    REQUIRE(std::abs(instance.poseState().localTransform(head).rotation.z) > 0.01f);
}


TEST_CASE("23. Canonical AnimationClip validation rejects malformed BoneID tracks", "[runtime][animation_clip]") {
    AnimationClip clip;
    clip.clipId = "validation";
    clip.durationSeconds = 1.0f;

    BoneTrack track;
    track.targetBoneId = CanonicalBones::Head;
    track.translations = {
        {0.75f, glm::vec3{0.0f, 0.0f, 0.0f}},
        {0.25f, glm::vec3{1.0f, 0.0f, 0.0f}}
    };
    clip.tracks.push_back(track);
    REQUIRE_FALSE(validateAnimationClip(clip));

    clip.tracks[0].translations = {
        {0.0f, glm::vec3{0.0f, 0.0f, 0.0f}},
        {1.0f, glm::vec3{1.0f, 0.0f, 0.0f}}
    };
    REQUIRE(validateAnimationClip(clip));

    clip.tracks.push_back(clip.tracks[0]);
    REQUIRE_FALSE(validateAnimationClip(clip));

    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Output, 0, 1}
    };
    graph.outputNode = 2;
    auto invalidClip = std::make_shared<AnimationClip>(clip);
    REQUIRE_FALSE(validateAnimationGraph(graph, {invalidClip}));
}


TEST_CASE("24. AnimationGraphPlayer advances, applies playback speed, and clamps non-looping playback", "[runtime][animation_graph]") {
    auto asset = makeSharedTestAsset();
    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());

    auto clip = std::make_shared<AnimationClip>();
    clip->clipId = "timed";
    clip->durationSeconds = 1.0f;
    BoneTrack track;
    track.targetBoneId = CanonicalBones::Head;
    track.translations = {
        {0.0f, glm::vec3{0.0f, 0.4f, 0.0f}},
        {1.0f, glm::vec3{0.2f, 0.4f, 0.0f}}
    };
    clip->tracks.push_back(track);

    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Output, 0, 1}
    };
    graph.outputNode = 2;

    AnimationGraphPlayer player;
    REQUIRE(player.setGraph(graph, {clip}, false));
    player.setSpeed(2.0f);
    player.play();
    REQUIRE(player.isPlaying());

    REQUIRE(player.update(0.25f, instance));
    REQUIRE_THAT(player.currentTime(), WithinAbs(0.5f, 1e-6f));
    const JointIndex head = instance.poseState().findJoint(CanonicalBones::Head);
    REQUIRE(head != kInvalidJointIndex);
    REQUIRE_THAT(instance.poseState().localTransform(head).translation.x, WithinAbs(0.1f, 1e-5f));

    REQUIRE(player.update(1.0f, instance));
    REQUIRE_THAT(player.currentTime(), WithinAbs(1.0f, 1e-6f));
    REQUIRE_FALSE(player.isPlaying());
    REQUIRE_THAT(instance.poseState().localTransform(head).translation.x, WithinAbs(0.2f, 1e-5f));
}

TEST_CASE("15. Runtime mesh deformation applies morph deltas before multi-influence skinning", "[runtime][deformation]") {
    auto asset = makeSharedTestAsset();
    asset->meshes[0].tangents = {{1,0,0,1}, {1,0,0,1}, {1,0,0,1}};
    asset->morphTargets[0].normalDeltas = {{0,0.1f,0}, {0,0.1f,0}, {0,0.1f,0}};
    asset->morphTargets[0].tangentDeltas = {{0,0.1f,0}, {0,0.1f,0}, {0,0.1f,0}};
    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());

    REQUIRE(instance.morphState().setMorphWeight("head.smile", 1.0f));
    DeformedMeshBuffers bindBuffers;
    REQUIRE(instance.evaluateDeformedMesh(0, bindBuffers));
    REQUIRE(bindBuffers.positions.size() == asset->meshes[0].positions.size());
    REQUIRE_THAT(bindBuffers.positions[0].y, WithinAbs(0.01f, 1e-5f));
    REQUIRE_THAT(bindBuffers.normals[0].y, WithinAbs(0.0995037f, 1e-5f));
    REQUIRE_THAT(bindBuffers.normals[0].z, WithinAbs(0.995037f, 1e-5f));
    REQUIRE(bindBuffers.tangents.size() == 3);
    // The tangent is Gram-Schmidt orthogonalized against the morphed normal.
    // Expected direction is normalize((1, 0.1, 0) - n * dot(n, (1, 0.1, 0))).
    REQUIRE_THAT(bindBuffers.tangents[0].x, WithinAbs(0.9950860f, 1e-5f));
    REQUIRE_THAT(bindBuffers.tangents[0].y, WithinAbs(0.0985234f, 1e-5f));
    REQUIRE_THAT(bindBuffers.tangents[0].z, WithinAbs(-0.00985234f, 1e-5f));
    REQUIRE_THAT(glm::dot(glm::vec3(bindBuffers.tangents[0]), bindBuffers.normals[0]),
                 WithinAbs(0.0f, 1e-5f));

    const JointIndex head = instance.poseState().findJoint(CanonicalBones::Head);
    REQUIRE(head != kInvalidJointIndex);
    Transform movedHead = instance.poseState().localTransform(head);
    movedHead.translation.x += 0.2f;
    REQUIRE(instance.poseState().setLocalTransform(head, movedHead));
    REQUIRE(instance.poseState().evaluateModelPose());
    REQUIRE(instance.poseState().computeSkinMatrices());

    DeformedMeshBuffers posedBuffers;
    REQUIRE(instance.evaluateDeformedMesh(0, posedBuffers));
    REQUIRE_THAT(posedBuffers.positions[0].x, WithinAbs(0.2f, 1e-4f));
    REQUIRE_THAT(posedBuffers.positions[0].y, WithinAbs(0.01f, 1e-5f));
}


TEST_CASE("ImportedExternal custom morph targets remain editable without native body or face semantics", "[runtime][morph][external]") {
    auto externalAsset = makeSharedTestAsset();
    externalAsset->origin = AvatarOrigin::ImportedExternal;
    externalAsset->sourceProvenance.sourceFormat = "gltf";
    externalAsset->expressions.clear();
    externalAsset->morphTargets[0].category = MorphCategory::Custom;

    AvatarInstance instance = AvatarInstance::create(externalAsset);
    REQUIRE(instance.isReady());
    REQUIRE(instance.canShowGenericMorphUI());
    REQUIRE_FALSE(instance.canShowBodyMorphUI());
    REQUIRE_FALSE(instance.canShowFaceMorphUI());
    REQUIRE_FALSE(instance.canShowExpressionUI());

    REQUIRE(instance.morphState().setMorphWeight("head.smile", 0.5f));
    MeshMorphDeltaBuffer deltas;
    REQUIRE(instance.evaluateMorphDeltas(0, deltas));
    REQUIRE_THAT(deltas.positionDeltas[0].y, WithinAbs(0.005f, 1e-5f));

    const AvatarSaveData saved = instance.exportSaveData();
    REQUIRE(saved.morphWeights.contains("head.smile"));
    REQUIRE_THAT(saved.morphWeights.at("head.smile"), WithinAbs(0.5f, 1e-5f));

    AvatarInstance restored = AvatarInstance::create(externalAsset);
    REQUIRE(restored.applySaveData(saved));
    REQUIRE_THAT(*restored.morphState().morphWeight("head.smile"), WithinAbs(0.5f, 1e-5f));
}



TEST_CASE("Body masks are topology-bound and merge independently across visible garments", "[runtime][appearance][body_mask]") {
    auto asset = makeSharedTestAsset();
    asset->meshes[0].sourceTopologyId = "hm08";
    asset->meshes[0].sourceTopologyVersion = "1.0";
    HiddenFaceGroup mask;
    mask.targetMeshIndex = 0;
    mask.firstIndex = 0;
    mask.indexCount = 3;
    mask.maskTag = "torso-under-garment";
    mask.targetSourceTopologyId = asset->meshes[0].sourceTopologyId;
    mask.targetSourceTopologyVersion = asset->meshes[0].sourceTopologyVersion;
    mask.targetVertexCount = static_cast<std::uint32_t>(asset->meshes[0].vertexCount());
    mask.targetIndexCount = static_cast<std::uint32_t>(asset->meshes[0].indices.size());
    mask.targetTopologyFingerprint = asset->meshes[0].topologyFingerprint();
    asset->appearance.entries[0].meshIndices = {1};
    asset->appearance.entries[0].hiddenFaceGroups.push_back(mask);
    AppearanceEntry second;
    second.itemId = "shirt_01";
    second.slot = AppearanceSlot::Clothing;
    second.meshIndices = {1};
    second.hiddenFaceGroups.push_back(mask);
    asset->appearance.entries.push_back(second);
    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());
    REQUIRE(instance.appearanceState().bodyTriangleMask(0).size() == 1);
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 1u);
    // Both garments contribute the same triangle mask and own the same garment mesh.
    // Hiding one item must remove only its contribution.
    REQUIRE(instance.appearanceState().setItemVisible("jacket_01", false));
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 1u);
    REQUIRE(instance.appearanceState().isMeshVisible(1));

    // Re-enabling and disabling repeatedly must be idempotent, not accumulate stale bits.
    REQUIRE(instance.appearanceState().setItemVisible("jacket_01", true));
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 1u);
    REQUIRE(instance.appearanceState().setItemVisible("jacket_01", false));
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 1u);

    REQUIRE(instance.appearanceState().setItemVisible("shirt_01", false));
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 0u);
    REQUIRE_FALSE(instance.appearanceState().isMeshVisible(1));
    REQUIRE(instance.appearanceState().setItemVisible("shirt_01", true));
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 1u);
    REQUIRE(instance.appearanceState().isMeshVisible(1));
}

TEST_CASE("SkinPackage preserves explicit UV channel while legacy packages retain UV0", "[runtime][skin_package][uv]") {
    SkinPackageManifest package;
    package.skinId = "uv_channel_test";
    package.headSkin = SkinZoneSpec{};
    package.headSkin->baseColorUri = "head.png";
    package.headSkin->texCoordSet = 1;
    package.bodySkin = SkinZoneSpec{};
    package.bodySkin->baseColorUri = "body.png";
    package.bodySkin->texCoordSet = 2;
    SkinPackageManifest decoded;
    std::string error;
    REQUIRE(parseSkinPackageJson(serializeSkinPackageJson(package), decoded, &error));
    REQUIRE(decoded.headSkin->texCoordSet == 1u);
    REQUIRE(decoded.bodySkin->texCoordSet == 2u);
    const std::string legacy = R"({"format":"uvw-skin-override-v1","zones":{"HeadSkin":{"baseColorUri":"legacy.png"}}})";
    SkinPackageManifest legacyPackage;
    REQUIRE(parseSkinPackageJson(legacy, legacyPackage, &error));
    REQUIRE_FALSE(legacyPackage.headSkin->texCoordSet.has_value());
}


TEST_CASE("SkinPackage parser rejects trailing data, duplicate zones and empty texture references", "[runtime][skin_package][validation]") {
    std::string error;
    SkinPackageManifest parsed;
    const std::string valid = R"({"format":"uvw-skin-override-v1","zones":{"HeadSkin":{"baseColorUri":"head.png"}}})";

    REQUIRE_FALSE(parseSkinPackageJson(valid + " garbage", parsed, &error));
    REQUIRE(error.find("trailing data") != std::string::npos);

    const std::string duplicateZone =
        R"({"format":"uvw-skin-override-v1","zones":{"HeadSkin":{"baseColorUri":"a.png"},"HeadSkin":{"baseColorUri":"b.png"}}})";
    REQUIRE_FALSE(parseSkinPackageJson(duplicateZone, parsed, &error));
    REQUIRE(error.find("duplicate or malformed zone key") != std::string::npos);

    const std::string duplicateZones =
        R"({"format":"uvw-skin-override-v1","zones":{"HeadSkin":{"baseColorUri":"a.png"}},"zones":{"BodySkin":{"baseColorUri":"b.png"}}})";
    REQUIRE_FALSE(parseSkinPackageJson(duplicateZones, parsed, &error));
    REQUIRE(error.find("duplicate JSON key: zones") != std::string::npos);

    const std::string emptyTexture =
        R"({"format":"uvw-skin-override-v1","zones":{"HeadSkin":{"baseColorUri":""}}})";
    REQUIRE_FALSE(parseSkinPackageJson(emptyTexture, parsed, &error));
    REQUIRE(error.find("baseColorUri") != std::string::npos);

    const std::string duplicateField =
        R"({"format":"uvw-skin-override-v1","zones":{"HeadSkin":{"baseColorUri":"a.png","baseColorUri":"b.png"}}})";
    REQUIRE_FALSE(parseSkinPackageJson(duplicateField, parsed, &error));

    const std::string duplicateRootField =
        R"({"format":"uvw-skin-override-v1","format":"other","zones":{"HeadSkin":{"baseColorUri":"a.png"}}})";
    REQUIRE_FALSE(parseSkinPackageJson(duplicateRootField, parsed, &error));

    const std::string unicodeName =
        R"({"format":"uvw-skin-override-v1","displayName":"\u4e2d\u6587 \uD83D\uDE00","zones":{"HeadSkin":{"baseColorUri":"head.png"}}})";
    REQUIRE(parseSkinPackageJson(unicodeName, parsed, &error));
    REQUIRE(parsed.displayName == "中文 😀");

    const std::string invalidSurrogate =
        R"({"format":"uvw-skin-override-v1","displayName":"\uD83D","zones":{"HeadSkin":{"baseColorUri":"head.png"}}})";
    REQUIRE_FALSE(parseSkinPackageJson(invalidSurrogate, parsed, &error));

    const std::string invalidUnknownValue =
        R"({"format":"uvw-skin-override-v1","extension":NaN,"zones":{"HeadSkin":{"baseColorUri":"head.png"}}})";
    REQUIRE_FALSE(parseSkinPackageJson(invalidUnknownValue, parsed, &error));

    const std::string validUnknownValue =
        R"({"format":"uvw-skin-override-v1","extension":{"enabled":true,"weights":[0.25,1e-2,null]},"zones":{"HeadSkin":{"baseColorUri":"head.png"}}})";
    REQUIRE(parseSkinPackageJson(validUnknownValue, parsed, &error));
}

TEST_CASE("Garment surface-frame offsets rotate with the body's Morph-deformed triangle", "[runtime][clothing][morph]") {
    auto asset = makeSharedTestAsset();
    MorphTargetData tilt;
    tilt.morphId = "body.tilt";
    tilt.name = "Body Tilt";
    tilt.category = MorphCategory::Custom;
    tilt.meshIndex = 0;
    tilt.positionDeltas = {{0,0,0}, {0,0,0}, {0,0,1.0f}};
    asset->morphTargets.push_back(tilt);

    ClothingFitBinding fit;
    fit.clothingMeshIndex = 1;
    fit.bodyMeshIndex = 0;
    asset->meshes[0].sourceTopologyId = "hm08";
    asset->meshes[0].sourceTopologyVersion = "1.0";
    fit.targetSourceTopologyId = "hm08";
    fit.targetSourceTopologyVersion = "1.0";
    fit.targetVertexCount = static_cast<std::uint32_t>(asset->meshes[0].vertexCount());
    fit.targetIndexCount = static_cast<std::uint32_t>(asset->meshes[0].indices.size());
    fit.targetTopologyFingerprint = asset->meshes[0].topologyFingerprint();
    for (int i = 0; i < 3; ++i) {
        ClothingVertexFit vertexFit;
        vertexFit.bodyVertexIndices[0] = 0;
        vertexFit.bodyVertexIndices[1] = 1;
        vertexFit.bodyVertexIndices[2] = 2;
        vertexFit.weights[0] = 1.0f;
        vertexFit.weights[1] = 0.0f;
        vertexFit.weights[2] = 0.0f;
        vertexFit.surfaceFrameOffset = {0.0f, 0.0f, 0.1f};
        vertexFit.hasSurfaceFrameOffset = true;
        fit.vertexFits.push_back(vertexFit);
    }
    asset->appearance.entries[0].meshIndices = {1};
    asset->appearance.entries[0].clothingFits.push_back(fit);

    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());
    REQUIRE(instance.morphState().setMorphWeight("body.tilt", 1.0f));

    std::vector<glm::vec3> positions;
    REQUIRE(instance.evaluateClothingPositions("jacket_01", 0, positions));
    REQUIRE(positions.size() == 3);
    const float diagonal = 0.1f / std::sqrt(2.0f);
    REQUIRE_THAT(positions[0].x, WithinAbs(0.0f, 1e-5f));
    REQUIRE_THAT(positions[0].y, WithinAbs(-diagonal, 1e-5f));
    REQUIRE_THAT(positions[0].z, WithinAbs(diagonal, 1e-5f));

    DeformedMeshBuffers deformedClothing;
    REQUIRE(instance.evaluateClothingDeformedMesh("jacket_01", 0, deformedClothing));
    REQUIRE(deformedClothing.positions.size() == asset->meshes[1].vertexCount());
}

TEST_CASE("RuntimeMeshDeformer rejects non-finite morph results without publishing partial streams", "[runtime][deformation][regression]") {
    auto asset = makeSharedTestAsset();
    REQUIRE_FALSE(asset->skinning.empty());
    std::vector<glm::mat4> skinMatrices(
        asset->deformSkeleton.jointCount(), glm::mat4{1.0f});

    MeshMorphDeltaBuffer deltas;
    deltas.positionDeltas = {
        glm::vec3{0.0f},
        glm::vec3{std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f},
        glm::vec3{0.0f}
    };

    DeformedMeshBuffers output;
    output.positions = {{9.0f, 8.0f, 7.0f}};
    output.normals = {{6.0f, 5.0f, 4.0f}};
    output.tangents = {{3.0f, 2.0f, 1.0f, -1.0f}};

    REQUIRE_FALSE(RuntimeMeshDeformer::evaluate(*asset, 0, skinMatrices, deltas, output));
    REQUIRE(output.positions.size() == 1);
    REQUIRE(output.normals.size() == 1);
    REQUIRE(output.tangents.size() == 1);
    REQUIRE(output.positions[0].x == 9.0f);
    REQUIRE(output.positions[0].y == 8.0f);
    REQUIRE(output.positions[0].z == 7.0f);
    REQUIRE(output.normals[0].x == 6.0f);
    REQUIRE(output.normals[0].y == 5.0f);
    REQUIRE(output.normals[0].z == 4.0f);
    REQUIRE(output.tangents[0].x == 3.0f);
    REQUIRE(output.tangents[0].y == 2.0f);
    REQUIRE(output.tangents[0].z == 1.0f);
    REQUIRE(output.tangents[0].w == -1.0f);
}


TEST_CASE("Morph revision invalidates cached clothing fits without accumulating refit offsets", "[runtime][clothing][morph][cache]") {
    auto asset = makeSharedTestAsset();
    asset->meshes[0].sourceTopologyId = "hm08";
    asset->meshes[0].sourceTopologyVersion = "1.0";

    MorphTargetData bodyMorph;
    bodyMorph.morphId = "body.raise";
    bodyMorph.name = "Body Raise";
    bodyMorph.category = MorphCategory::Custom;
    bodyMorph.meshIndex = 0;
    bodyMorph.positionDeltas = {
        {0.0f, 0.2f, 0.0f}, {0.0f, 0.2f, 0.0f}, {0.0f, 0.2f, 0.0f}
    };
    asset->morphTargets.push_back(bodyMorph);

    MorphTargetData garmentMorph;
    garmentMorph.morphId = "garment.raise";
    garmentMorph.name = "Garment Raise";
    garmentMorph.category = MorphCategory::Custom;
    garmentMorph.meshIndex = 1;
    garmentMorph.positionDeltas = {
        {0.0f, 0.05f, 0.0f}, {0.0f, 0.05f, 0.0f}, {0.0f, 0.05f, 0.0f}
    };
    asset->morphTargets.push_back(garmentMorph);

    ClothingFitBinding fit;
    fit.clothingMeshIndex = 1;
    fit.bodyMeshIndex = 0;
    fit.targetSourceTopologyId = asset->meshes[0].sourceTopologyId;
    fit.targetSourceTopologyVersion = asset->meshes[0].sourceTopologyVersion;
    fit.targetVertexCount = static_cast<std::uint32_t>(asset->meshes[0].vertexCount());
    fit.targetIndexCount = static_cast<std::uint32_t>(asset->meshes[0].indices.size());
    fit.targetTopologyFingerprint = asset->meshes[0].topologyFingerprint();
    for (std::uint32_t vertex = 0; vertex < 3; ++vertex) {
        ClothingVertexFit vertexFit;
        vertexFit.bodyVertexIndices[0] = 0;
        vertexFit.bodyVertexIndices[1] = 1;
        vertexFit.bodyVertexIndices[2] = 2;
        vertexFit.weights[0] = vertex == 0 ? 1.0f : 0.0f;
        vertexFit.weights[1] = vertex == 1 ? 1.0f : 0.0f;
        vertexFit.weights[2] = vertex == 2 ? 1.0f : 0.0f;
        fit.vertexFits.push_back(vertexFit);
    }
    asset->appearance.entries[0].meshIndices = {1};
    asset->appearance.entries[0].clothingFits.push_back(fit);

    AvatarInstance instance = AvatarInstance::create(asset);
    REQUIRE(instance.isReady());
    // Isolate this test from the fixture's unrelated default teeth morph on mesh 1.
    REQUIRE(instance.morphState().setMorphWeight("teeth.smile", 0.0f));

    std::vector<glm::vec3> originalFit;
    REQUIRE(instance.evaluateClothingPositions("jacket_01", 0, originalFit));
    REQUIRE(instance.morphState().setMorphWeight("body.raise", 1.0f));

    std::vector<glm::vec3> raisedFit;
    REQUIRE(instance.evaluateClothingPositions("jacket_01", 0, raisedFit));
    REQUIRE(raisedFit.size() == originalFit.size());
    REQUIRE_THAT(raisedFit[0].y - originalFit[0].y, WithinAbs(0.2f, 1e-5f));

    DeformedMeshBuffers combined;
    REQUIRE(instance.morphState().setMorphWeight("garment.raise", 1.0f));
    REQUIRE(instance.evaluateClothingDeformedMesh("jacket_01", 0, combined));
    REQUIRE_THAT(combined.positions[0].y - raisedFit[0].y, WithinAbs(0.05f, 1e-5f));

    instance.morphState().resetToDefaults();
    std::vector<glm::vec3> restoredFit;
    REQUIRE(instance.evaluateClothingPositions("jacket_01", 0, restoredFit));
    REQUIRE(restoredFit.size() == originalFit.size());
    for (std::size_t vertex = 0; vertex < originalFit.size(); ++vertex) {
        REQUIRE_THAT(restoredFit[vertex].x, WithinAbs(originalFit[vertex].x, 1e-6f));
        REQUIRE_THAT(restoredFit[vertex].y, WithinAbs(originalFit[vertex].y, 1e-6f));
        REQUIRE_THAT(restoredFit[vertex].z, WithinAbs(originalFit[vertex].z, 1e-6f));
    }

    const std::uint64_t before = instance.morphState().revision();
    REQUIRE(instance.morphState().setMorphWeight("body.raise", 0.5f));
    REQUIRE(instance.morphState().revision() > before);
    REQUIRE(instance.evaluateClothingPositions("jacket_01", 0, restoredFit));
    REQUIRE_THAT(restoredFit[0].y - originalFit[0].y, WithinAbs(0.1f, 1e-5f));
}
