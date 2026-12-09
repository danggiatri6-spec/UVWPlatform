#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <limits>

#include <uvw/avatar/CanonicalReferencePose.hpp>

#include "uvw/asset/AvatarAsset.hpp"

using namespace uvw::asset;
using namespace uvw::avatar;

namespace {

MeshData makeTriangleMesh(const std::string& name, std::uint32_t materialIdx = 0) {
    MeshData m;
    m.name = name;
    m.positions = {
        {0.0f, 0.0f, 0.0f},
        {1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
    };
    m.normals = {
        {0.0f, 0.0f, 1.0f},
        {0.0f, 0.0f, 1.0f},
        {0.0f, 0.0f, 1.0f},
    };
    m.texCoords0 = {
        {0.0f, 0.0f},
        {1.0f, 0.0f},
        {0.0f, 1.0f},
    };
    m.indices = {0, 1, 2};
    m.submeshes = {SubmeshRange{0, 3, materialIdx}};
    m.recomputeBoundingBox();
    return m;
}

SkinningData makeUniformSkinning(std::uint32_t meshIdx, std::size_t vertexCount, JointIndex joint) {
    SkinningData skin;
    skin.meshIndex = meshIdx;
    for (std::size_t v = 0; v < vertexCount; ++v) {
        const SkinInfluence inf[1] = {SkinInfluence{joint, 1.0f}};
        skin.addVertexInfluences(inf);
    }
    return skin;
}

AvatarAsset makeMinimalValidAvatarAsset() {
    AvatarAsset asset;
    asset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000aa";
    asset.identity.schemaVersion = "1.0.0";
    asset.metadata.displayName = "UnitTestAvatar";

    auto& skel = asset.deformSkeleton;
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

    asset.canonicalRig.bind(CanonicalBones::Hips, hips);
    asset.canonicalRig.bind(CanonicalBones::Spine, spine);
    asset.canonicalRig.bind(CanonicalBones::Head, head);
    asset.canonicalRig.bind(CanonicalBones::LeftUpperArm, lua);
    asset.canonicalRig.bind(CanonicalBones::LeftLowerArm, lla);
    asset.canonicalRig.bind(CanonicalBones::LeftHand, lh);
    asset.canonicalRig.bind(CanonicalBones::RightUpperArm, rua);
    asset.canonicalRig.bind(CanonicalBones::RightLowerArm, rla);
    asset.canonicalRig.bind(CanonicalBones::RightHand, rh);
    asset.canonicalRig.bind(CanonicalBones::LeftUpperLeg, lul);
    asset.canonicalRig.bind(CanonicalBones::LeftLowerLeg, lll);
    asset.canonicalRig.bind(CanonicalBones::LeftFoot, lf);
    asset.canonicalRig.bind(CanonicalBones::RightUpperLeg, rul);
    asset.canonicalRig.bind(CanonicalBones::RightLowerLeg, rll);
    asset.canonicalRig.bind(CanonicalBones::RightFoot, rf);

    REQUIRE(asset.bindPose.buildFromSkeleton(asset.deformSkeleton));
    REQUIRE(asset.canonicalRefPose.buildFromSkeleton(asset.deformSkeleton, asset.canonicalRig));

    MaterialData mat;
    mat.name = "BodyPBR";
    asset.materials.push_back(mat);

    MeshData body = makeTriangleMesh("Body", 0);
    body.resourceId = "mesh_body";
    asset.meshes.push_back(body);

    asset.skinning.push_back(makeUniformSkinning(0, 3, hips));
    asset.resources.push_back(ResourceRef{"mesh_body", "buffers/mesh_lod0.glb", 1024, std::string(64, 'a'), "model/gltf-binary"});
    return asset;
}

} // namespace

TEST_CASE("1. Minimal valid AvatarAsset passes validation", "[asset]") {
    const AvatarAsset asset = makeMinimalValidAvatarAsset();
    const auto res = AvatarAssetValidator::validate(asset);
    REQUIRE(res.valid);
    REQUIRE(res.errors.empty());
}

TEST_CASE("2 & 4. Multi-mesh (Body, Head, Eyes, Static Accessory) sharing DeformSkeleton", "[asset]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    asset.meshes.push_back(makeTriangleMesh("Head", 0));
    asset.meshes.push_back(makeTriangleMesh("Eyes", 0));
    asset.meshes.push_back(makeTriangleMesh("StaticHat", 0)); // Static accessory: NO SkinningData!

    const JointIndex headIdx = asset.canonicalRig.findJoint(CanonicalBones::Head);
    asset.skinning.push_back(makeUniformSkinning(1, 3, headIdx));
    asset.skinning.push_back(makeUniformSkinning(2, 3, headIdx));

    const auto res = AvatarAssetValidator::validate(asset);
    REQUIRE(res.valid);
    REQUIRE(asset.meshes.size() == 4);
    REQUIRE(asset.skinning.size() == 3); // StaticHat has no SkinningData
}

TEST_CASE("3. Different meshes use different VertexAttributeLayout", "[asset][layout]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();

    MeshData usuvHead = makeTriangleMesh("USUVHead", 0);
    usuvHead.tangents = {{1, 0, 0, 1}, {1, 0, 0, 1}, {1, 0, 0, 1}};
    usuvHead.texCoords1 = {{0.1f, 0.2f}, {0.3f, 0.4f}, {0.5f, 0.6f}};
    usuvHead.texCoords2 = {{0.2f, 0.3f}, {0.4f, 0.5f}, {0.6f, 0.7f}};
    usuvHead.vertexColors = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}};

    MeshData simpleCol = makeTriangleMesh("SimpleProxy", 0);
    simpleCol.normals.clear();
    simpleCol.texCoords0.clear();

    const auto headLayout = usuvHead.computeAttributeLayout();
    const auto proxyLayout = simpleCol.computeAttributeLayout();
    REQUIRE(headLayout.layoutVersion == 2);
    REQUIRE(headLayout.attributes.size() == 7);
    REQUIRE(std::any_of(headLayout.attributes.begin(), headLayout.attributes.end(), [](const auto& attr) {
        return attr.semantic == VertexAttributeSemantic::TexCoord2;
    }));
    REQUIRE(proxyLayout.attributes.size() == 1); // Position only

    asset.meshes.push_back(usuvHead);
    asset.meshes.push_back(simpleCol);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);
}

TEST_CASE("4. Variable joint influences per vertex (6 influences on vertex 0, 2 on vertex 1)", "[asset][skinning]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    SkinningData varSkin;
    varSkin.meshIndex = 0;
    const SkinInfluence v0[6] = {
        {0, 0.3f}, {1, 0.2f}, {2, 0.1f}, {3, 0.15f}, {4, 0.15f}, {5, 0.1f}
    };
    const SkinInfluence v1[2] = {{0, 0.4f}, {1, 0.6f}};
    const SkinInfluence v2[1] = {{0, 1.0f}};
    varSkin.addVertexInfluences(v0);
    varSkin.addVertexInfluences(v1);
    varSkin.addVertexInfluences(v2);

    asset.skinning[0] = varSkin;
    REQUIRE(asset.skinning[0].vertexInfluences(0).size() == 6);
    REQUIRE(asset.skinning[0].vertexInfluences(1).size() == 2);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);
}

TEST_CASE("5. Skinning vertex count mismatch and invalid weights rejected", "[asset][skinning]") {
    SECTION("Vertex count mismatch") {
        AvatarAsset asset = makeMinimalValidAvatarAsset();
        asset.skinning[0].addVertexInfluences(std::span<const SkinInfluence>{});
        REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
    }

    SECTION("Out-of-range JointIndex") {
        AvatarAsset asset = makeMinimalValidAvatarAsset();
        asset.skinning[0].influences[0] = SkinInfluence{999, 1.0f};
        REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
    }

    SECTION("Zero-weight vertex in skinned mesh") {
        AvatarAsset asset = makeMinimalValidAvatarAsset();
        asset.skinning[0].influences[0].weight = 0.0f;
        REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
    }
}

TEST_CASE("6 & 7. MorphTarget vertex count mismatch and multi-mesh LogicalExpression", "[asset][morph]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    asset.meshes.push_back(makeTriangleMesh("Teeth", 0));

    MorphTargetData headSmile;
    headSmile.morphId = "head.smile";
    headSmile.name = "Head Smile";
    headSmile.category = MorphCategory::Expression;
    headSmile.meshIndex = 0;
    headSmile.positionDeltas = {{0.01f, 0, 0}, {0, 0.01f, 0}, {0, 0, 0.01f}};

    MorphTargetData teethSmile;
    teethSmile.morphId = "teeth.smile";
    teethSmile.name = "Teeth Smile";
    teethSmile.category = MorphCategory::Expression;
    teethSmile.meshIndex = 1;
    teethSmile.positionDeltas = {{0.005f, 0, 0}, {0, 0.005f, 0}, {0, 0, 0.005f}};

    asset.morphTargets.push_back(headSmile);
    asset.morphTargets.push_back(teethSmile);

    LogicalExpression smileExpr;
    smileExpr.expressionId = "happy";
    smileExpr.displayName = "Happy";
    smileExpr.bindings = {{"head.smile", 1.0f}, {"teeth.smile", 0.8f}};
    asset.expressions.push_back(smileExpr);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    // Mismatched Morph vertex count fails
    asset.morphTargets[0].positionDeltas.pop_back();
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
}

TEST_CASE("8, 9 & 10. Shared Texture Resource, Missing Texture Resource, and Invalid Mesh ResourceRef", "[asset][resources]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    asset.resources.push_back(ResourceRef{"tex_skin_albedo", "textures/skin.ktx2", 4096, std::string(64, 'b'), "image/ktx2"});
    asset.materials[0].baseColorTexture = TextureRef{"tex_skin_albedo", 0};

    MaterialData mat2;
    mat2.name = "HeadPBR";
    mat2.baseColorTexture = TextureRef{"tex_skin_albedo", 0}; // Shared texture!
    asset.materials.push_back(mat2);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    // Missing texture resource fails
    asset.materials[1].normalTexture = TextureRef{"tex_missing_normal", 0};
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);

    // Missing mesh resource fails
    asset.materials[1].normalTexture = TextureRef{};
    asset.meshes[0].resourceId = "mesh_missing";
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
}

TEST_CASE("11. Unknown AssetExtensions preserved and IBM isolated from ReferencePose", "[asset][extensions]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    ExtensionValue::Object nested;
    nested["tailPhysicsStiffness"] = 0.85;
    nested["tags"] = ExtensionValue::Array{"fox", "stylized"};
    asset.extensions["vendor.custom.tail"] = nested;

    const AvatarAsset copied = asset;
    REQUIRE(copied.extensions == asset.extensions);

    const JointIndex hipsIdx = asset.canonicalRig.findJoint(CanonicalBones::Hips);
    const glm::mat4 ibmBefore = asset.bindPose.inverseBindMatrix(hipsIdx);
    asset.canonicalRefPose = CanonicalReferencePose::buildCanonicalTPose();
    REQUIRE(asset.bindPose.inverseBindMatrix(hipsIdx) == ibmBefore);
    REQUIRE(AvatarAssetValidator::validate(copied).valid);
}

TEST_CASE("12. Empty mesh, invalid indices, NaN, and Infinity rejected", "[asset][validation]") {
    AvatarAsset a1 = makeMinimalValidAvatarAsset();
    a1.meshes[0].positions.clear();
    REQUIRE_FALSE(AvatarAssetValidator::validate(a1).valid);

    AvatarAsset a2 = makeMinimalValidAvatarAsset();
    a2.meshes[0].indices[2] = 42;
    REQUIRE_FALSE(AvatarAssetValidator::validate(a2).valid);

    AvatarAsset a3 = makeMinimalValidAvatarAsset();
    a3.meshes[0].positions[0].x = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_FALSE(AvatarAssetValidator::validate(a3).valid);

    AvatarAsset a4 = makeMinimalValidAvatarAsset();
    a4.meshes[0].normals[0].y = std::numeric_limits<float>::infinity();
    REQUIRE_FALSE(AvatarAssetValidator::validate(a4).valid);
}

TEST_CASE("13. Dual-track AvatarOrigin validation (NativeMakeHuman vs ImportedExternal)", "[asset][origin]") {
    SECTION("Valid NativeMakeHuman with complete manifest passes") {
        AvatarAsset native = makeMinimalValidAvatarAsset();
        native.origin = AvatarOrigin::NativeMakeHuman;
        native.sourceProvenance.sourceFormat = "native";
        native.nativeManifest.manifestId = "mh_base_female_01";
        native.nativeManifest.topologyStandard = "makehuman-base-v1";
        native.nativeManifest.skeletonStandard = "uvw-canonical-56";
        native.nativeManifest.morphTargetSetVersion = "1.0.0";
        native.nativeManifest.hasBodyMorphSliders = true;
        native.nativeManifest.hasFaceMorphSliders = true;
        native.nativeManifest.hasMuscleMorphSliders = true;

        MorphTargetData bodyMorph;
        bodyMorph.morphId = "body.height";
        bodyMorph.name = "Body Height";
        bodyMorph.category = MorphCategory::Body;
        bodyMorph.meshIndex = 0;
        bodyMorph.positionDeltas = {{0, 0.05f, 0}, {0, 0.05f, 0}, {0, 0.05f, 0}};
        native.morphTargets.push_back(bodyMorph);

        REQUIRE(AvatarAssetValidator::validate(native).valid);
    }

    SECTION("NativeMakeHuman missing manifest or incompatible sourceFormat fails") {
        AvatarAsset missingManifest = makeMinimalValidAvatarAsset();
        missingManifest.origin = AvatarOrigin::NativeMakeHuman;
        REQUIRE_FALSE(AvatarAssetValidator::validate(missingManifest).valid);

        AvatarAsset badSource = makeMinimalValidAvatarAsset();
        badSource.origin = AvatarOrigin::NativeMakeHuman;
        badSource.sourceProvenance.sourceFormat = "vrm";
        badSource.nativeManifest.manifestId = "mh_fake";
        badSource.nativeManifest.topologyStandard = "makehuman-base-v1";
        badSource.nativeManifest.skeletonStandard = "uvw-canonical-56";
        badSource.nativeManifest.morphTargetSetVersion = "1.0.0";
        REQUIRE_FALSE(AvatarAssetValidator::validate(badSource).valid);
    }

    SECTION("ImportedExternal static OBJ without skeleton passes without skinning") {
        AvatarAsset objAsset;
        objAsset.origin = AvatarOrigin::ImportedExternal;
        objAsset.sourceProvenance.sourceFormat = "obj";
        objAsset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000cc";
        objAsset.identity.schemaVersion = "1.0.0";
        MaterialData mat;
        mat.name = "ObjMat";
        objAsset.materials.push_back(mat);
        objAsset.meshes.push_back(makeTriangleMesh("StaticObj", 0));

        REQUIRE(AvatarAssetValidator::validate(objAsset).valid);
    }
}

TEST_CASE("14. MaterialSemanticRole and HiddenFaceGroup clothing mask validation", "[asset][appearance]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    asset.materials[0].semanticRole = MaterialSemanticRole::BodySkin;

    AppearanceEntry shirt;
    shirt.itemId = "tshirt_01";
    shirt.slot = AppearanceSlot::Clothing;
    shirt.hiddenFaceGroups.push_back(HiddenFaceGroup{0, 0, 3, "torso_upper"});
    asset.appearance.entries.push_back(shirt);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    // Out-of-range index range in HiddenFaceGroup must fail
    asset.appearance.entries[0].hiddenFaceGroups[0].indexCount = 6;
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
}

TEST_CASE("15. ClothingFitBinding barycentric surface fitting validation", "[asset][clothing]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();
    asset.meshes.push_back(makeTriangleMesh("JacketMesh", 0));

    ClothingFitBinding fit;
    fit.clothingMeshIndex = 1;
    fit.bodyMeshIndex = 0;
    fit.vertexFits = {
        ClothingVertexFit{{0, 1, 2}, {0.5f, 0.5f, 0.0f}, {0.0f, 0.0f, 0.02f}},
        ClothingVertexFit{{0, 1, 2}, {0.0f, 0.5f, 0.5f}, {0.0f, 0.0f, 0.02f}},
        ClothingVertexFit{{0, 1, 2}, {0.5f, 0.0f, 0.5f}, {0.0f, 0.0f, 0.02f}},
    };

    AppearanceEntry jacket;
    jacket.itemId = "jacket_01";
    jacket.slot = AppearanceSlot::Clothing;
    jacket.meshIndices = {1};
    jacket.clothingFits.push_back(fit);
    asset.appearance.entries.push_back(jacket);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    auto& storedFit = asset.appearance.entries[0].clothingFits[0];
    storedFit.hasMhcloScaleReferences = true;
    storedFit.mhcloScaleReferences[0] = ClothingAxisScaleReference{{0, 1}, 1.0f, 0u};
    storedFit.mhcloScaleReferences[1] = ClothingAxisScaleReference{{0, 2}, 1.0f, 1u};
    storedFit.mhcloScaleReferences[2] = ClothingAxisScaleReference{{1, 2}, 1.0f, 2u};
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    storedFit.mhcloScaleReferences[2].coordinateAxis = 1u;
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
    storedFit.mhcloScaleReferences[2].coordinateAxis = 2u;
    storedFit.mhcloScaleReferences[1].bodyVertexIndices[1] = 99u;
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
    storedFit.mhcloScaleReferences[1].bodyVertexIndices[1] = 2u;
    storedFit.mhcloScaleReferences[0].referenceDistance = 0.0f;
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
    storedFit.mhcloScaleReferences[0].referenceDistance = 1.0f;
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    // Unnormalized barycentric weights must fail
    asset.appearance.entries[0].clothingFits[0].vertexFits[0].weights[0] = 0.9f;
    REQUIRE_FALSE(AvatarAssetValidator::validate(asset).valid);
}

TEST_CASE("Appearance entries require unique non-empty item identifiers", "[asset][appearance][identity]") {
    AvatarAsset asset = makeMinimalValidAvatarAsset();

    AppearanceEntry shirt;
    shirt.itemId = "shirt_01";
    shirt.slot = AppearanceSlot::Clothing;
    asset.appearance.entries.push_back(shirt);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    AppearanceEntry jacket;
    jacket.itemId = "jacket_01";
    jacket.slot = AppearanceSlot::Clothing;
    asset.appearance.entries.push_back(jacket);
    REQUIRE(AvatarAssetValidator::validate(asset).valid);

    asset.appearance.entries.back().itemId = "shirt_01";
    const auto duplicate = AvatarAssetValidator::validate(asset);
    REQUIRE_FALSE(duplicate.valid);
    REQUIRE(std::any_of(duplicate.errors.begin(), duplicate.errors.end(),
        [](const std::string& error) {
            return error.find("unique, non-empty itemId") != std::string::npos;
        }));

    asset.appearance.entries.back().itemId.clear();
    const auto empty = AvatarAssetValidator::validate(asset);
    REQUIRE_FALSE(empty.valid);
    REQUIRE(std::any_of(empty.errors.begin(), empty.errors.end(),
        [](const std::string& error) {
            return error.find("unique, non-empty itemId") != std::string::npos;
        }));
}
