#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "uvw/asset/AvatarAsset.hpp"
#include "uvw/avatar/CanonicalBoneRegistry.hpp"
#include "uvw/avatar/MathTypes.hpp"
#include "uvw/avatar/PoseBuffer.hpp"
#include "uvw/import/AvatarAssetBuilder.hpp"
#include "uvw/import/GlbImporter.hpp"
#include "uvw/import/MockAvatarImporters.hpp"
#include "uvw/import/ObjImporter.hpp"
#include "uvw/runtime/avatar/AvatarInstance.hpp"
#include "uvw/runtime/avatar/AnimationGraphPlayer.hpp"

using Catch::Matchers::WithinAbs;
using namespace uvw::avatar;
using namespace uvw::asset;
using namespace uvw::import;
using namespace uvw::runtime::avatar;

namespace {

void expectMat4Near(const glm::mat4& actual, const glm::mat4& expected, float eps = 1e-4f) {
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            REQUIRE_THAT(actual[col][row], WithinAbs(expected[col][row], eps));
        }
    }
}

void expectVec3Near(const glm::vec3& actual, const glm::vec3& expected, float eps = 1e-4f) {
    REQUIRE_THAT(actual.x, WithinAbs(expected.x, eps));
    REQUIRE_THAT(actual.y, WithinAbs(expected.y, eps));
    REQUIRE_THAT(actual.z, WithinAbs(expected.z, eps));
}

} // namespace

TEST_CASE("Overte-migrated Transform::inverse satisfies T * T^-1 = I", "[phase1][math]") {
    Transform t;
    t.translation = glm::vec3(1.25f, -0.4f, 2.75f);
    t.rotation = glm::normalize(glm::angleAxis(0.85f, glm::normalize(glm::vec3(1.0f, 2.0f, -0.5f))));
    // TRS inverse is exact in pure TRS space for rigid + uniform-scale transforms
    t.scale = glm::vec3(1.5f, 1.5f, 1.5f);

    const Transform inv = t.inverse();
    const Transform identity = Transform::compose(t, inv);

    expectVec3Near(identity.translation, glm::vec3(0.0f));
    expectVec3Near(identity.scale, glm::vec3(1.0f));
    expectMat4Near(identity.toMatrix(), glm::mat4(1.0f));
    expectMat4Near(t.toMatrix() * inv.toMatrix(), glm::mat4(1.0f));
}

TEST_CASE("Overte-migrated Transform::blend interpolates T/S linearly and R via shortest-arc SLERP", "[phase1][math]") {
    Transform a;
    a.translation = glm::vec3(0.0f, 1.0f, 0.0f);
    a.rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    a.scale = glm::vec3(1.0f, 1.0f, 1.0f);

    Transform b;
    b.translation = glm::vec3(2.0f, 3.0f, -4.0f);
    // Use negative hemisphere to verify shortest-arc SLERP avoids 360-degree flip
    const glm::quat rot90Y = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
    b.rotation = -rot90Y;
    b.scale = glm::vec3(3.0f, 2.0f, 1.0f);

    const Transform mid = Transform::blend(a, b, 0.5f);
    expectVec3Near(mid.translation, glm::vec3(1.0f, 2.0f, -2.0f));
    expectVec3Near(mid.scale, glm::vec3(2.0f, 1.5f, 1.0f));

    const glm::quat expectedMidRot = glm::angleAxis(glm::quarter_pi<float>(), glm::vec3(0.0f, 1.0f, 0.0f));
    const float dotProduct = std::abs(glm::dot(glm::normalize(mid.rotation), glm::normalize(expectedMidRot)));
    REQUIRE_THAT(dotProduct, WithinAbs(1.0f, 1e-4f));

    // Endpoints
    const Transform at0 = Transform::blend(a, b, 0.0f);
    const Transform at1 = Transform::blend(a, b, 1.0f);
    expectVec3Near(at0.translation, a.translation);
    expectVec3Near(at1.translation, b.translation);
}

TEST_CASE("Overte-migrated Transform::mirrorX mirrors X translation and rotation without negative scale", "[phase1][math]") {
    Transform left;
    left.translation = glm::vec3(0.35f, 1.2f, 0.1f);
    left.rotation = glm::angleAxis(0.6f, glm::vec3(0.0f, 0.0f, 1.0f));
    left.scale = glm::vec3(1.2f, 1.0f, 0.9f);

    const Transform right = left.mirrorX();
    expectVec3Near(right.translation, glm::vec3(-0.35f, 1.2f, 0.1f));
    expectVec3Near(right.scale, left.scale);
    REQUIRE(right.scale.x > 0.0f);

    // Double mirrorX restores original transform
    const Transform restored = right.mirrorX();
    expectVec3Near(restored.translation, left.translation);
    const float rotDot = std::abs(glm::dot(glm::normalize(restored.rotation), glm::normalize(left.rotation)));
    REQUIRE_THAT(rotDot, WithinAbs(1.0f, 1e-4f));
}

TEST_CASE("PoseBuffer::evaluateAbsolutePose matches evaluateFK model matrices", "[phase1][skeleton]") {
    MockGltfImporter importer;
    const ImportResult res = importer.importFromMemory("fk_test");
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);

    const auto& skel = res.asset->deformSkeleton;
    PoseBuffer pose;
    pose.resize(skel.jointCount());
    pose.resetToBindPose(res.asset->bindPose);

    // Rotate Spine and LeftUpperArm
    const JointIndex spineIdx = res.asset->canonicalRig.findJoint(CanonicalBones::Spine);
    const JointIndex armIdx = res.asset->canonicalRig.findJoint(CanonicalBones::LeftUpperArm);
    REQUIRE(spineIdx != kInvalidJointIndex);
    REQUIRE(armIdx != kInvalidJointIndex);

    Transform spineLocal = pose.localTransform(spineIdx);
    spineLocal.rotation = glm::angleAxis(0.3f, glm::vec3(1.0f, 0.0f, 0.0f));
    pose.setLocalTransform(spineIdx, spineLocal);

    Transform armLocal = pose.localTransform(armIdx);
    armLocal.rotation = glm::angleAxis(-0.5f, glm::vec3(0.0f, 0.0f, 1.0f));
    pose.setLocalTransform(armIdx, armLocal);

    REQUIRE(pose.evaluateFK(skel));

    for (JointIndex i = 0; i < static_cast<JointIndex>(skel.jointCount()); ++i) {
        const Transform absPose = pose.evaluateAbsolutePose(skel, i);
        expectMat4Near(absPose.toMatrix(), pose.modelMatrix(i), 1e-3f);
    }
}

TEST_CASE("Mock glTF and SL Bento importers produce consistent valid AvatarAssets", "[phase1][import]") {
    MockGltfImporter gltf;
    MockSlBentoImporter sl;

    const ImportResult gltfRes = gltf.importFromMemory("gltf_unit");
    const ImportResult slRes = sl.importFromMemory("sl_unit");

    REQUIRE(gltfRes.success);
    REQUIRE(slRes.success);
    REQUIRE(gltfRes.asset != nullptr);
    REQUIRE(slRes.asset != nullptr);

    for (const auto& asset : {gltfRes.asset, slRes.asset}) {
        REQUIRE(asset->deformSkeleton.jointCount() >= 15);
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::Hips));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::Spine));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::Head));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::LeftUpperArm));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::RightUpperArm));
        REQUIRE(AvatarAssetValidator::validate(*asset).valid);
    }

    REQUIRE(gltfRes.asset->deformSkeleton.jointCount() == 16);
    REQUIRE(slRes.asset->deformSkeleton.jointCount() == 16);
}

TEST_CASE("MockGltfImporter no_neck variant tolerates missing optional Neck bone", "[phase1][import][mapping]") {
    MockGltfImporter gltf;
    const ImportResult res = gltf.importFromMemory("no_neck");

    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);
    REQUIRE(res.asset->deformSkeleton.jointCount() == 15);
    REQUIRE_FALSE(res.asset->canonicalRig.hasBone(CanonicalBones::Neck));
    REQUIRE(res.asset->canonicalRig.hasBone(CanonicalBones::Head));
    REQUIRE(AvatarAssetValidator::validate(*res.asset).valid);
}

TEST_CASE("AvatarAssetBuilder rejects invalid asset with Error diagnostics", "[phase1][import][diagnostics]") {
    AvatarAssetBuilder builder;
    builder.setIdentity(AssetIdentity{"invalid-test-id", "BrokenAsset"});
    // Deliberately add no joints / no Hips / no meshes
    const ImportResult res = builder.build();

    REQUIRE_FALSE(res.success);
    REQUIRE(res.asset == nullptr);
    REQUIRE_FALSE(res.diagnostics.empty());

    bool hasError = false;
    for (const auto& diag : res.diagnostics) {
        if (diag.severity == DiagnosticSeverity::Error) {
            hasError = true;
        }
    }
    REQUIRE(hasError);
}

TEST_CASE("Multiple AvatarInstances share AvatarAsset while isolating Pose, Morph, and Appearance state", "[phase1][runtime]") {
    MockGltfImporter importer;
    const ImportResult res = importer.importFromMemory("shared_rig");
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);

    std::string errA;
    std::string errB;
    AvatarInstance instA = AvatarInstance::create(res.asset, &errA);
    AvatarInstance instB = AvatarInstance::create(res.asset, &errB);

    REQUIRE(instA.isReady());
    REQUIRE(instB.isReady());
    REQUIRE(instA.id() != instB.id());
    REQUIRE(instA.asset().get() == res.asset.get());
    REQUIRE(instB.asset().get() == res.asset.get());

    // Mutate pose on A only
    const JointIndex headIdx = instA.poseState().findJoint(CanonicalBones::Head);
    REQUIRE(headIdx != kInvalidJointIndex);
    Transform headPose = instA.poseState().localTransform(headIdx);
    headPose.rotation = glm::angleAxis(0.45f, glm::vec3(0.0f, 1.0f, 0.0f));
    REQUIRE(instA.poseState().setLocalTransform(headIdx, headPose));
    REQUIRE(instA.poseState().evaluateModelPose());
    REQUIRE(instB.poseState().evaluateModelPose());

    // B's Head local transform must remain untouched (bind pose identity)
    const Transform& bHead = instB.poseState().localTransform(headIdx);
    REQUIRE_THAT(bHead.rotation.w, WithinAbs(1.0f, 1e-4f));
    REQUIRE_THAT(instA.poseState().localTransform(headIdx).rotation.w, WithinAbs(headPose.rotation.w, 1e-4f));
}

TEST_CASE("Real Wavefront ObjImporter parses quad, materials, and creates non-animatable static AvatarInstance", "[import][obj]") {
    const char* objText = R"(
# Simple quad with two materials
v 0.0 0.0 0.0
v 1.0 0.0 0.0
v 1.0 1.0 0.0
v 0.0 1.0 0.0
vt 0.0 0.0
vt 1.0 0.0
vt 1.0 1.0
vt 0.0 1.0
vn 0.0 0.0 1.0
usemtl BodyMat
f 1/1/1 2/2/1 3/3/1 4/4/1
)";

    ObjImporter importer;
    const ImportResult res = importer.importFromMemory(objText);
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);
    REQUIRE(res.asset->origin == uvw::asset::AvatarOrigin::ImportedExternal);
    REQUIRE(res.asset->sourceProvenance.sourceFormat == "obj");
    REQUIRE(res.asset->meshes.size() == 1);
    REQUIRE(res.asset->meshes[0].positions.size() == 4);
    REQUIRE(res.asset->meshes[0].indices.size() == 6); // Quad fan-triangulated to 2 triangles
    REQUIRE(res.asset->materials.size() == 1);
    REQUIRE(res.asset->materials[0].name == "BodyMat");

    AvatarInstance inst = AvatarInstance::create(res.asset);
    REQUIRE(inst.isReady());
    REQUIRE_FALSE(inst.canUseAnimation());
    REQUIRE_FALSE(inst.canShowBodyMorphUI());
}

TEST_CASE("Real GlbImporter parses binary glTF 2.0 GLB with 15 canonical bones and skinning", "[import][glb]") {
    // Build a minimal valid GLB v2 binary with 15 canonical joints + 1 skinned triangle
    std::vector<std::uint8_t> bin;
    auto appendBytes = [&](const void* data, std::size_t sz) {
        const auto* p = static_cast<const std::uint8_t*>(data);
        bin.insert(bin.end(), p, p + sz);
    };
    const float positions[9] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    const std::size_t posOffset = bin.size();
    appendBytes(positions, sizeof(positions));

    const std::uint16_t indices[3] = {0, 1, 2};
    const std::size_t idxOffset = bin.size();
    appendBytes(indices, sizeof(indices));
    while (bin.size() % 4 != 0) bin.push_back(0);

    const std::uint8_t joints[12] = {0,0,0,0, 0,0,0,0, 0,0,0,0};
    const std::size_t jntOffset = bin.size();
    appendBytes(joints, sizeof(joints));

    const float weights[12] = {1,0,0,0, 1,0,0,0, 1,0,0,0};
    const std::size_t wgtOffset = bin.size();
    appendBytes(weights, sizeof(weights));

    const float animationTimes[2] = {0.0f, 1.0f};
    const std::size_t timeOffset = bin.size();
    appendBytes(animationTimes, sizeof(animationTimes));
    const float headTranslations[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.2f, 0.0f};
    const std::size_t translationOffset = bin.size();
    appendBytes(headTranslations, sizeof(headTranslations));
    const float headRotations[8] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.70710678f, 0.0f, 0.70710678f};
    const std::size_t rotationOffset = bin.size();
    appendBytes(headRotations, sizeof(headRotations));
    const float headScales[6] = {1.0f, 1.0f, 1.0f, 1.2f, 1.2f, 1.2f};
    const std::size_t scaleOffset = bin.size();
    appendBytes(headScales, sizeof(headScales));
    float inverseBindMatrices[15 * 16]{};
    for (int joint = 0; joint < 15; ++joint)
        for (int axis = 0; axis < 4; ++axis)
            inverseBindMatrices[joint * 16 + axis * 4 + axis] = 1.0f;
    const std::size_t inverseBindOffset = bin.size();
    appendBytes(inverseBindMatrices, sizeof(inverseBindMatrices));

    std::string json = R"({
      "asset": {"version": "2.0"},
      "buffers": [{"byteLength": )" + std::to_string(bin.size()) + R"(}],
      "bufferViews": [
        {"buffer": 0, "byteOffset": )" + std::to_string(posOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(idxOffset) + R"(, "byteLength": 6},
        {"buffer": 0, "byteOffset": )" + std::to_string(jntOffset) + R"(, "byteLength": 12},
        {"buffer": 0, "byteOffset": )" + std::to_string(wgtOffset) + R"(, "byteLength": 48},
        {"buffer": 0, "byteOffset": )" + std::to_string(timeOffset) + R"(, "byteLength": 8},
        {"buffer": 0, "byteOffset": )" + std::to_string(translationOffset) + R"(, "byteLength": 24},
        {"buffer": 0, "byteOffset": )" + std::to_string(rotationOffset) + R"(, "byteLength": 32},
        {"buffer": 0, "byteOffset": )" + std::to_string(scaleOffset) + R"(, "byteLength": 24},
        {"buffer": 0, "byteOffset": )" + std::to_string(inverseBindOffset) + R"(, "byteLength": 960}
      ],
      "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 1, "componentType": 5123, "count": 3, "type": "SCALAR"},
        {"bufferView": 2, "componentType": 5121, "count": 3, "type": "VEC4"},
        {"bufferView": 3, "componentType": 5126, "count": 3, "type": "VEC4"},
        {"bufferView": 4, "componentType": 5126, "count": 2, "type": "SCALAR"},
        {"bufferView": 5, "componentType": 5126, "count": 2, "type": "VEC3"},
        {"bufferView": 6, "componentType": 5126, "count": 2, "type": "VEC4"},
        {"bufferView": 7, "componentType": 5126, "count": 2, "type": "VEC3"},
        {"bufferView": 8, "componentType": 5126, "count": 15, "type": "MAT4"}
      ],
      "materials": [{"name": "GlbBody", "pbrMetallicRoughness": {"baseColorFactor": [1,1,1,1]}}],
      "meshes": [{"name": "Body", "primitives": [{"attributes": {"POSITION": 0, "JOINTS_0": 2, "WEIGHTS_0": 3}, "indices": 1, "material": 0}]}],
      "nodes": [
        {"name": "Hips", "translation": [0, 1, 0], "children": [1, 9, 12]},
        {"name": "Spine", "translation": [0, 0.2, 0], "children": [15, 3, 6]},
        {"name": "Head", "translation": [0, 0.4, 0]},
        {"name": "LeftUpperArm", "translation": [0.2, 0.3, 0], "children": [4]},
        {"name": "LeftLowerArm", "translation": [0.3, 0, 0], "children": [5]},
        {"name": "LeftHand", "translation": [0.25, 0, 0]},
        {"name": "RightUpperArm", "translation": [-0.2, 0.3, 0], "children": [7]},
        {"name": "RightLowerArm", "translation": [-0.3, 0, 0], "children": [8]},
        {"name": "RightHand", "translation": [-0.25, 0, 0]},
        {"name": "LeftUpperLeg", "translation": [0.1, -0.05, 0], "children": [10]},
        {"name": "LeftLowerLeg", "translation": [0, -0.45, 0], "children": [11]},
        {"name": "LeftFoot", "translation": [0, -0.45, 0]},
        {"name": "RightUpperLeg", "translation": [-0.1, -0.05, 0], "children": [13]},
        {"name": "RightLowerLeg", "translation": [0, -0.45, 0], "children": [14]},
        {"name": "RightFoot", "translation": [0, -0.45, 0]},
        {"name": "HeadTwistHelper", "matrix": [1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0.2,0,1], "children": [2]}
      ],
      "skins": [{"inverseBindMatrices": 8, "joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}],
      "animations": [
        {
          "name": "HeadLift",
          "samplers": [
            {"input": 4, "output": 5, "interpolation": "LINEAR"},
            {"input": 4, "output": 6, "interpolation": "LINEAR"},
            {"input": 4, "output": 7, "interpolation": "LINEAR"}
          ],
          "channels": [
            {"sampler": 0, "target": {"node": 2, "path": "translation"}},
            {"sampler": 1, "target": {"node": 2, "path": "rotation"}},
            {"sampler": 2, "target": {"node": 2, "path": "scale"}}
          ]
        },
        {
          "name": "HipsMove",
          "samplers": [{"input": 4, "output": 5, "interpolation": "LINEAR"}],
          "channels": [{"sampler": 0, "target": {"node": 0, "path": "translation"}}]
        },
        {
          "name": "UnsupportedStep",
          "samplers": [{"input": 4, "output": 5, "interpolation": "STEP"}],
          "channels": [{"sampler": 0, "target": {"node": 2, "path": "translation"}}]
        }
      ]
    })";
    while (json.size() % 4 != 0) json.push_back(' ');

    const std::uint32_t totalLen = 12u + 8u + static_cast<std::uint32_t>(json.size()) + 8u + static_cast<std::uint32_t>(bin.size());
    std::vector<std::uint8_t> glb;
    auto pushU32 = [&](std::uint32_t v) {
        glb.push_back(static_cast<std::uint8_t>(v & 0xFFu));
        glb.push_back(static_cast<std::uint8_t>((v >> 8u) & 0xFFu));
        glb.push_back(static_cast<std::uint8_t>((v >> 16u) & 0xFFu));
        glb.push_back(static_cast<std::uint8_t>((v >> 24u) & 0xFFu));
    };
    pushU32(0x46546C67u); // "glTF"
    pushU32(2u);
    pushU32(totalLen);
    pushU32(static_cast<std::uint32_t>(json.size()));
    pushU32(0x4E4F534Au); // "JSON"
    glb.insert(glb.end(), json.begin(), json.end());
    pushU32(static_cast<std::uint32_t>(bin.size()));
    pushU32(0x004E4942u); // "BIN"
    glb.insert(glb.end(), bin.begin(), bin.end());

    GlbImporter importer;
    const ImportResult res = importer.importFromBytes(glb);
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);
    REQUIRE(res.asset->origin == uvw::asset::AvatarOrigin::ImportedExternal);
    REQUIRE(res.asset->sourceProvenance.sourceFormat == "gltf");
    REQUIRE(res.asset->deformSkeleton.jointCount() == 16); // Skin joints plus intermediary helper
    const JointIndex assetHelper = res.asset->deformSkeleton.findJoint("HeadTwistHelper");
    const JointIndex assetHead = res.asset->canonicalRig.findJoint(CanonicalBones::Head);
    REQUIRE(assetHelper != kInvalidJointIndex);
    REQUIRE(assetHead != kInvalidJointIndex);
    REQUIRE(res.asset->deformSkeleton.joint(assetHead).parentIndex == assetHelper);
    REQUIRE(res.sourceSkeleton.has_value());
    REQUIRE(res.sourceSkeleton->validate());
    REQUIRE(res.sourceSkeleton->sourceFormat == SourceSkeletonFormat::Gltf);
    REQUIRE(res.sourceSkeleton->coordinateSystem == SourceCoordinateSystem::Gltf);
    REQUIRE(res.sourceSkeleton->joints.size() == 16); // 15 skin joints + intermediary helper
    const auto helper = std::find_if(res.sourceSkeleton->joints.begin(), res.sourceSkeleton->joints.end(),
        [](const SkeletonProfileJoint& joint) { return joint.name == "HeadTwistHelper"; });
    REQUIRE(helper != res.sourceSkeleton->joints.end());
    REQUIRE(helper->isHelper);
    REQUIRE(helper->hasDeformationRole);
    REQUIRE(helper->hasRestModel);
    const auto headSource = std::find_if(res.sourceSkeleton->joints.begin(), res.sourceSkeleton->joints.end(),
        [](const SkeletonProfileJoint& joint) { return joint.name == "Head"; });
    REQUIRE(headSource != res.sourceSkeleton->joints.end());
    REQUIRE(headSource->parentIndex == std::distance(res.sourceSkeleton->joints.begin(), helper));
    REQUIRE_THAT(headSource->restModel.translation.y, WithinAbs(1.8f, 1e-5f));
    REQUIRE(headSource->hasInverseBindMatrix);
    REQUIRE_THAT(headSource->inverseBindMatrix[0][0], WithinAbs(1.0f, 1e-5f));
    REQUIRE(res.asset->skinning.size() == 1);
    REQUIRE(res.animations.size() == 2);
    REQUIRE(res.animations[0].displayName == "HeadLift");
    REQUIRE_THAT(res.animations[0].durationSeconds, WithinAbs(1.0f, 1e-5f));
    REQUIRE(res.animations[0].tracks.size() == 1);
    REQUIRE(res.animations[0].tracks[0].targetBoneId == CanonicalBones::Head);
    REQUIRE(res.animations[0].tracks[0].translations.size() == 2);
    REQUIRE_THAT(res.animations[0].tracks[0].translations[1].value.y, WithinAbs(0.2f, 1e-5f));
    REQUIRE(res.animations[0].tracks[0].rotations.size() == 2);
    REQUIRE_THAT(res.animations[0].tracks[0].rotations[1].value.w, WithinAbs(0.70710678f, 1e-5f));
    REQUIRE_THAT(res.animations[0].tracks[0].rotations[1].value.y, WithinAbs(0.70710678f, 1e-5f));
    REQUIRE(res.animations[0].tracks[0].scales.size() == 2);
    REQUIRE_THAT(res.animations[0].tracks[0].scales[1].value.x, WithinAbs(1.2f, 1e-5f));
    REQUIRE(validateAnimationClip(res.animations[0]));
    REQUIRE(res.animations[1].displayName == "HipsMove");
    REQUIRE(res.animations[1].tracks.size() == 1);
    REQUIRE(res.animations[1].tracks[0].targetBoneId == CanonicalBones::Hips);
    REQUIRE(validateAnimationClip(res.animations[1]));
    REQUIRE(std::any_of(res.diagnostics.begin(), res.diagnostics.end(), [](const ImportDiagnostic& diagnostic) {
        return diagnostic.code == "GLB-ANIM-INTERPOLATION";
    }));

    AvatarInstance inst = AvatarInstance::create(res.asset);
    REQUIRE(inst.isReady());
    REQUIRE(inst.canUseAnimation());
    REQUIRE_FALSE(inst.canShowBodyMorphUI());

    auto importedClip = std::make_shared<AnimationClip>(res.animations[0]);
    AnimationGraph graph;
    graph.nodes = {
        {1, AnimationGraphNodeKind::Clip, 0},
        {2, AnimationGraphNodeKind::Output, 0, 1}
    };
    graph.outputNode = 2;
    AnimationGraphPlayer player;
    REQUIRE(player.setGraph(graph, {importedClip}, false));
    player.setTime(0.5f);
    REQUIRE(player.evaluateCurrentPose(inst));
    const JointIndex head = inst.poseState().findJoint(CanonicalBones::Head);
    REQUIRE(head != kInvalidJointIndex);
    REQUIRE_THAT(inst.poseState().localTransform(head).translation.y, WithinAbs(0.1f, 1e-5f));
}
