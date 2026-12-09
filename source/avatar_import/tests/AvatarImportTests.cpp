#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>\n#include <span>\n#include <vector>
#include <utility>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "uvw/asset/AvatarAsset.hpp"
#include "uvw/avatar/CanonicalBoneRegistry.hpp"
#include "uvw/avatar/MathTypes.hpp"
#include "uvw/avatar/PoseBuffer.hpp"
#include "uvw/import/AvatarAssetBuilder.hpp"
#include "uvw/import/GlbVrmImporter.hpp"
#include "uvw/import/MockAvatarImporters.hpp"
#include "uvw/import/MhcloClothingImporter.hpp"
#include "uvw/import/MhwWeightsImporter.hpp"
#include "uvw/import/MhwSidecarResolver.hpp"
#include "uvw/import/ObjImporter.hpp"
#include "uvw/runtime/avatar/AvatarInstance.hpp"
#include "uvw/runtime/avatar/AvatarRuntimeCapabilities.hpp"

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
    MockVrmImporter importer;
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

TEST_CASE("Mock VRM, glTF, and SL Bento importers produce consistent valid AvatarAssets", "[phase1][import]") {
    MockVrmImporter vrm;
    MockGltfImporter gltf;
    MockSlBentoImporter sl;

    const ImportResult vrmRes = vrm.importFromMemory("vrm_unit");
    const ImportResult gltfRes = gltf.importFromMemory("gltf_unit");
    const ImportResult slRes = sl.importFromMemory("sl_unit");

    REQUIRE(vrmRes.success);
    REQUIRE(gltfRes.success);
    REQUIRE(slRes.success);

    REQUIRE(vrmRes.asset != nullptr);
    REQUIRE(gltfRes.asset != nullptr);
    REQUIRE(slRes.asset != nullptr);

    // Every mock builds a multi-joint humanoid rig with valid validator output
    for (const auto& asset : {vrmRes.asset, gltfRes.asset, slRes.asset}) {
        REQUIRE(asset->deformSkeleton.jointCount() >= 15);
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::Hips));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::Spine));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::Head));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::LeftUpperArm));
        REQUIRE(asset->canonicalRig.hasBone(CanonicalBones::RightUpperArm));

        const auto validation = AvatarAssetValidator::validate(*asset);
        REQUIRE(validation.valid);
    }

    // All three mocks produce identical canonical joint counts (15 core + Neck = 16)
    REQUIRE(vrmRes.asset->deformSkeleton.jointCount() == 16);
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
    MockVrmImporter importer;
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

TEST_CASE("Real GlbVrmImporter parses binary GLB/VRM with 15 Canonical bones and skinning", "[import][glb]") {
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

    const float weights[12] = {0.75f,0,0,0, 0.75f,0,0,0, 0.75f,0,0,0};
    const std::size_t wgtOffset = bin.size();
    appendBytes(weights, sizeof(weights));

    const float uv2[6] = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f};
    const std::size_t uv2Offset = bin.size();
    appendBytes(uv2, sizeof(uv2));

    const float baseNormals[9] = {0,0,1, 0,0,1, 0,0,1};
    const std::size_t baseNormalOffset = bin.size();
    appendBytes(baseNormals, sizeof(baseNormals));
    const float baseTangents[12] = {1,0,0,1, 1,0,0,1, 1,0,0,1};
    const std::size_t baseTangentOffset = bin.size();
    appendBytes(baseTangents, sizeof(baseTangents));
    const float morphPositions[9] = {0.0f, 0.1f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.3f, 0.0f};
    while (bin.size() % 4 != 0) bin.push_back(0);
    const std::size_t morphOffset = bin.size();
    appendBytes(morphPositions, sizeof(morphPositions));
    const float morphNormals[9] = {0.0f, 0.0f, 0.1f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.3f};
    const std::size_t morphNormalOffset = bin.size();
    appendBytes(morphNormals, sizeof(morphNormals));
    const float morphTangents[9] = {0.1f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f};
    const std::size_t morphTangentOffset = bin.size();
    appendBytes(morphTangents, sizeof(morphTangents));
    const std::uint8_t pngBytes[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    const std::size_t imageOffset = bin.size();
    appendBytes(pngBytes, sizeof(pngBytes));
    const std::uint8_t joints1[12] = {1,0,0,0, 1,0,0,0, 1,0,0,0};
    const std::size_t jnt1Offset = bin.size();
    appendBytes(joints1, sizeof(joints1));
    const std::uint8_t weights1[12] = {64,0,0,0, 64,0,0,0, 64,0,0,0};
    const std::size_t wgt1Offset = bin.size();
    appendBytes(weights1, sizeof(weights1));
    glm::mat4 inverseBindMatrices[15];
    for (auto& matrix : inverseBindMatrices) matrix = glm::mat4(1.0f);
    inverseBindMatrices[0][3][0] = -0.25f;
    const std::size_t ibmOffset = bin.size();
    appendBytes(inverseBindMatrices, sizeof(inverseBindMatrices));
    const std::uint8_t uv1[6] = {0, 255, 128, 64, 32, 16};
    const std::size_t uv1Offset = bin.size();
    appendBytes(uv1, sizeof(uv1));
    while (bin.size() % 4 != 0) bin.push_back(0);

    std::string json = R"({
      "asset": {"version": "2.0"},
      "extensions": {"VRM": {"exporterVersion": "unit-test"}},
      "buffers": [{"byteLength": )" + std::to_string(bin.size()) + R"(}],
      "bufferViews": [
        {"buffer": 0, "byteOffset": )" + std::to_string(posOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(idxOffset) + R"(, "byteLength": 6},
        {"buffer": 0, "byteOffset": )" + std::to_string(jntOffset) + R"(, "byteLength": 12},
        {"buffer": 0, "byteOffset": )" + std::to_string(wgtOffset) + R"(, "byteLength": 48},
        {"buffer": 0, "byteOffset": )" + std::to_string(uv2Offset) + R"(, "byteLength": 24},
        {"buffer": 0, "byteOffset": )" + std::to_string(morphOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(morphNormalOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(morphTangentOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(imageOffset) + R"(, "byteLength": 8},
        {"buffer": 0, "byteOffset": )" + std::to_string(jnt1Offset) + R"(, "byteLength": 12},
        {"buffer": 0, "byteOffset": )" + std::to_string(wgt1Offset) + R"(, "byteLength": 12},
        {"buffer": 0, "byteOffset": )" + std::to_string(ibmOffset) + R"(, "byteLength": 960},
        {"buffer": 0, "byteOffset": )" + std::to_string(uv1Offset) + R"(, "byteLength": 6},
        {"buffer": 0, "byteOffset": )" + std::to_string(baseNormalOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(baseTangentOffset) + R"(, "byteLength": 48}
      ],
      "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 1, "componentType": 5123, "count": 3, "type": "SCALAR"},
        {"bufferView": 2, "componentType": 5121, "count": 3, "type": "VEC4"},
        {"bufferView": 3, "componentType": 5126, "count": 3, "type": "VEC4"},
        {"bufferView": 4, "componentType": 5126, "count": 3, "type": "VEC2"},
        {"bufferView": 5, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 6, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 7, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 9, "componentType": 5121, "count": 3, "type": "VEC4"},
        {"bufferView": 10, "componentType": 5121, "normalized": true, "count": 3, "type": "VEC4"},
        {"bufferView": 11, "componentType": 5126, "count": 15, "type": "MAT4"},
        {"bufferView": 12, "componentType": 5121, "normalized": true, "count": 3, "type": "VEC2"},
        {"bufferView": 13, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 14, "componentType": 5126, "count": 3, "type": "VEC4"}
      ],
      "images": [{"bufferView": 8, "mimeType": "image/png"}, {"uri": "data:image/png;base64,iVBORw0KGgo="}],
      "textures": [{"source": 0}, {"source": 1}],
      "materials": [
        {"name": "BodyMat", "pbrMetallicRoughness": {"baseColorFactor": [1,1,1,1], "baseColorTexture": {"index": 1, "texCoord": 2}}, "normalTexture": {"index": 0}},
        {"name": "HeadMat"},
        {"name": "MPFB_Female_Base.female_casualsuit01"}
      ],
      "meshes": [{"name": "Body", "weights": [0.25], "extras": {"targetNames": ["TestSmile"]}, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 12, "TANGENT": 13, "JOINTS_0": 2, "WEIGHTS_0": 3, "JOINTS_1": 8, "WEIGHTS_1": 9, "TEXCOORD_1": 11, "TEXCOORD_2": 4}, "targets": [{"POSITION": 5, "NORMAL": 6, "TANGENT": 7}], "indices": 1, "material": 0}]}],
      "nodes": [
        {"name": "pelvis", "translation": [0, 1, 0], "children": [1, 9, 12]},
        {"name": "spine_01", "translation": [0, 0.2, 0], "children": [2, 3, 6]},
        {"name": "head", "translation": [0, 0.4, 0]},
        {"name": "upperarm_l", "translation": [0.2, 0.3, 0], "children": [4]},
        {"name": "lowerarm_l", "translation": [0.3, 0, 0], "children": [5]},
        {"name": "hand_l", "translation": [0.25, 0, 0]},
        {"name": "upperarm_r", "translation": [-0.2, 0.3, 0], "children": [7]},
        {"name": "lowerarm_r", "translation": [-0.3, 0, 0], "children": [8]},
        {"name": "hand_r", "translation": [-0.25, 0, 0]},
        {"name": "thigh_l", "translation": [0.1, -0.05, 0], "children": [10]},
        {"name": "calf_l", "translation": [0, -0.45, 0], "children": [11]},
        {"name": "foot_l", "translation": [0, -0.45, 0]},
        {"name": "thigh_r", "translation": [-0.1, -0.05, 0], "children": [13]},
        {"name": "calf_r", "translation": [0, -0.45, 0], "children": [14]},
        {"name": "foot_r", "translation": [0, -0.45, 0]},
        {"name": "BodyNode", "mesh": 0, "weights": [0.75]}
      ],
      "skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14], "inverseBindMatrices": 10}]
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

    GlbVrmImporter importer(AvatarSourceFormat::VrmBinary);
    const ImportResult res = importer.importFromBytes(glb);
    std::string diagnosticSummary;
    for (const auto& diagnostic : res.diagnostics) {
        if (!diagnosticSummary.empty()) diagnosticSummary += "\n";
        diagnosticSummary += diagnostic.code + ": " + diagnostic.message;
    }
    INFO(diagnosticSummary);
    REQUIRE(res.success);
    const auto buildGlbForJson = [&](std::string testJson) {
        while (testJson.size() % 4 != 0) testJson.push_back(' ');
        std::vector<std::uint8_t> bytes;
        const auto appendU32 = [&](std::uint32_t value) {
            bytes.push_back(static_cast<std::uint8_t>(value & 0xFFu));
            bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xFFu));
            bytes.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xFFu));
            bytes.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xFFu));
        };
        const std::uint32_t length = 12u + 8u + static_cast<std::uint32_t>(testJson.size()) +
                                     8u + static_cast<std::uint32_t>(bin.size());
        appendU32(0x46546C67u);
        appendU32(2u);
        appendU32(length);
        appendU32(static_cast<std::uint32_t>(testJson.size()));
        appendU32(0x4E4F534Au);
        bytes.insert(bytes.end(), testJson.begin(), testJson.end());
        appendU32(static_cast<std::uint32_t>(bin.size()));
        appendU32(0x004E4942u);
        bytes.insert(bytes.end(), bin.begin(), bin.end());
        return bytes;
    };
    const std::string meshNodeText = "\"name\": \"BodyNode\", \"mesh\": 0, \"weights\": [0.75]";
    const auto replaceOnce = [](std::string source, const std::string& from, const std::string& to) {
        const auto position = source.find(from);
        if (position == std::string::npos) return std::string{};
        source.replace(position, from.size(), to);
        return source;
    };

    const auto scaledJson = replaceOnce(json, meshNodeText,
        "\"name\": \"BodyNode\", \"mesh\": 0, \"scale\": [2, 1, 1], \"weights\": [0.75]");
    REQUIRE_FALSE(scaledJson.empty());
    const ImportResult scaledNode = importer.importFromBytes(buildGlbForJson(scaledJson));
    REQUIRE_FALSE(scaledNode.success);
    bool foundScaleDiagnostic = false;
    for (const auto& diagnostic : scaledNode.diagnostics)
        foundScaleDiagnostic = foundScaleDiagnostic || diagnostic.code == "GLB-NODE-TRANSFORM-03";
    REQUIRE(foundScaleDiagnostic);

    const auto translatedJson = replaceOnce(json, meshNodeText,
        "\"name\": \"BodyNode\", \"mesh\": 0, \"translation\": [0.25, 0, 0], \"weights\": [0.75]");
    REQUIRE_FALSE(translatedJson.empty());
    const ImportResult translatedNode = importer.importFromBytes(buildGlbForJson(translatedJson));
    REQUIRE_FALSE(translatedNode.success);
    bool foundTranslationDiagnostic = false;
    for (const auto& diagnostic : translatedNode.diagnostics)
        foundTranslationDiagnostic = foundTranslationDiagnostic || diagnostic.code == "GLB-NODE-TRANSFORM-03";
    REQUIRE(foundTranslationDiagnostic);

    const auto matrixJson = replaceOnce(json, meshNodeText,
        "\"name\": \"BodyNode\", \"mesh\": 0, \"matrix\": [2, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1], \"weights\": [0.75]");
    REQUIRE_FALSE(matrixJson.empty());
    const ImportResult matrixNode = importer.importFromBytes(buildGlbForJson(matrixJson));
    REQUIRE_FALSE(matrixNode.success);
    bool foundMatrixDiagnostic = false;
    for (const auto& diagnostic : matrixNode.diagnostics)
        foundMatrixDiagnostic = foundMatrixDiagnostic || diagnostic.code == "GLB-NODE-TRANSFORM-03";
    REQUIRE(foundMatrixDiagnostic);

    const auto instancedJson = replaceOnce(
        json, meshNodeText,
        meshNodeText + "}, {\"name\": \"DuplicateMeshNode\", \"mesh\": 0");
    REQUIRE_FALSE(instancedJson.empty());
    const ImportResult instancedMesh = importer.importFromBytes(buildGlbForJson(instancedJson));
    REQUIRE_FALSE(instancedMesh.success);
    bool foundInstanceDiagnostic = false;
    for (const auto& diagnostic : instancedMesh.diagnostics)
        foundInstanceDiagnostic = foundInstanceDiagnostic || diagnostic.code == "GLB-NODE-TRANSFORM-02";
    REQUIRE(foundInstanceDiagnostic);

    REQUIRE(res.asset != nullptr);
    REQUIRE(res.asset->origin == uvw::asset::AvatarOrigin::ImportedExternal);
    REQUIRE(res.asset->sourceProvenance.sourceFormat == "vrm");
    REQUIRE(res.asset->deformSkeleton.jointCount() == 15);
    REQUIRE(res.asset->skinning.size() == 1);
    REQUIRE(res.asset->skinning[0].vertexInfluences(0).size() == 2);
    REQUIRE_THAT(res.asset->skinning[0].vertexInfluences(0)[0].weight, WithinAbs(0.7493f, 0.002f));
    REQUIRE_THAT(res.asset->skinning[0].vertexInfluences(0)[1].weight, WithinAbs(0.2507f, 0.002f));
    REQUIRE(res.asset->skinning[0].inverseBindMatrices.size() == 15);
    REQUIRE_THAT(res.asset->skinning[0].inverseBindMatrices[0][3][0], WithinAbs(-0.25f, 1e-6f));
    // Runtime BindPose consumes the skin-provided IBM, not only the skeleton-derived fallback.
    REQUIRE_THAT(res.asset->bindPose.inverseBindMatrix(0)[3][0], WithinAbs(-0.25f, 1e-6f));
    REQUIRE(res.asset->canonicalRig.hasBone(CanonicalBones::Hips));
    REQUIRE(res.asset->canonicalRig.hasBone(CanonicalBones::Spine));
    REQUIRE(res.asset->canonicalRig.hasBone(CanonicalBones::Head));
    REQUIRE(res.asset->canonicalRig.hasBone(CanonicalBones::LeftUpperArm));
    REQUIRE(res.asset->canonicalRig.hasBone(CanonicalBones::RightUpperArm));
    REQUIRE(res.asset->meshes.size() == 1);
    REQUIRE(res.asset->meshes[0].normals.size() == 3);
    REQUIRE_THAT(res.asset->meshes[0].normals[0].z, WithinAbs(1.0f, 1e-6f));
    REQUIRE(res.asset->meshes[0].tangents.size() == 3);
    REQUIRE_THAT(res.asset->meshes[0].tangents[0].x, WithinAbs(1.0f, 1e-6f));
    REQUIRE(res.asset->meshes[0].texCoords1.size() == 3);
    REQUIRE_THAT(res.asset->meshes[0].texCoords1[0].x, WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords1[0].y, WithinAbs(1.0f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords1[1].x, WithinAbs(128.0f / 255.0f, 1e-6f));
    REQUIRE(res.asset->meshes[0].texCoords2.size() == 3);
    REQUIRE_THAT(res.asset->meshes[0].texCoords2[0].x, WithinAbs(0.1f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords2[2].y, WithinAbs(0.6f, 1e-6f));
    REQUIRE(res.asset->morphTargets.size() == 1);
    REQUIRE(res.asset->morphTargets[0].morphId == "Body::TestSmile::0");
    REQUIRE(res.asset->morphTargets[0].positionDeltas.size() == 3);
    REQUIRE(res.asset->morphTargets[0].normalDeltas.size() == 3);
    REQUIRE(res.asset->morphTargets[0].tangentDeltas.size() == 3);
    REQUIRE_THAT(res.asset->morphTargets[0].positionDeltas[2].y, WithinAbs(0.3f, 1e-6f));
    REQUIRE_THAT(res.asset->morphTargets[0].normalDeltas[1].z, WithinAbs(0.2f, 1e-6f));
    REQUIRE_THAT(res.asset->morphTargets[0].tangentDeltas[2].x, WithinAbs(0.3f, 1e-6f));
    // Node weights override the mesh-level default for the node instance.
    REQUIRE_THAT(res.asset->morphTargets[0].defaultWeight, WithinAbs(0.75f, 1e-6f));
    REQUIRE(res.asset->resources.size() == 2);
    REQUIRE(res.asset->resources[0].mediaType == "image/png");
    REQUIRE(res.asset->resources[0].byteLength == sizeof(pngBytes));
    REQUIRE(res.asset->resources[0].embeddedData.size() == sizeof(pngBytes));
    REQUIRE(res.asset->resources[1].mediaType == "image/png");
    REQUIRE(res.asset->resources[1].byteLength == sizeof(pngBytes));
    REQUIRE(res.asset->resources[1].embeddedData.size() == sizeof(pngBytes));
    REQUIRE(res.asset->materials[0].semanticRole == MaterialSemanticRole::BodySkin);
    REQUIRE(res.asset->materials[1].semanticRole == MaterialSemanticRole::HeadSkin);
    REQUIRE(res.asset->materials[2].semanticRole == MaterialSemanticRole::Clothing);
    REQUIRE(res.asset->materials[0].baseColorTexture.resourceId == res.asset->resources[1].resourceId);
    REQUIRE(res.asset->materials[0].baseColorTexture.texCoordSet == 2);
    REQUIRE(res.asset->materials[0].normalTexture.resourceId == res.asset->resources[0].resourceId);
    REQUIRE(AvatarAssetValidator::validate(*res.asset).valid);

    AvatarInstance inst = AvatarInstance::create(res.asset);
    REQUIRE(inst.isReady());
    REQUIRE(inst.canUseAnimation());
    REQUIRE_FALSE(inst.canShowBodyMorphUI());
}


TEST_CASE("MHCLO clothing mapping builds UVW garment fit and topology-bound Body Mask", "[mhclo][clothing]") {
    AvatarAsset asset;
    asset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000c1";
    asset.identity.schemaVersion = "1.0.0";
    // Imported MPFB2 assets use source topology identity; no NativeMakeHuman manifest is required.
    MeshData body;
    body.name = "BaseBody";
    body.sourceTopologyId = "makehuman-hm08-v1";
    body.sourceTopologyVersion = "1.0";
    body.sourceVertexCount = 3;
    body.sourceVertexIndices = {0, 1, 2};
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    body.recomputeBoundingBox();

    MeshData clothing;
    clothing.name = "Jacket";
    clothing.positions = {{0,0,0}, {0.5f,0.25f,0.0f}, {1,0,0}};
    clothing.indices = {0,1,2};
    clothing.submeshes = {SubmeshRange{0,3,0}};
    clothing.recomputeBoundingBox();
    asset.meshes = {body, clothing};
    SkinningData bodySkinning;
    bodySkinning.meshIndex = 0;
    const SkinInfluence bodyInf0[] = {{0, 1.0f}};
    const SkinInfluence bodyInf1[] = {{1, 1.0f}};
    const SkinInfluence bodyInf2[] = {{2, 1.0f}};
    bodySkinning.addVertexInfluences(bodyInf0);
    bodySkinning.addVertexInfluences(bodyInf1);
    bodySkinning.addVertexInfluences(bodyInf2);
    asset.skinning.push_back(bodySkinning);

    const std::string mhclo = R"(name jacket
basemesh makehuman-hm08-v1
x_scale 0 1 1.0
y_scale 0 2 1.0
z_scale 1 2 1.0
verts 999
0
0 1 2 0.5 0.25 0.25 0.01 0.02 0.03
1

delete_verts
0 - 2
)";
    AppearanceEntry entry;
    SkinningData clothingSkinning;
    std::string error;
    const bool builtEntry = MhcloClothingImporter::buildAppearanceEntry(
        mhclo, asset, 1, 0, "jacket_01", entry, &error, &clothingSkinning);
    INFO("MHCLO error: " << error);
    REQUIRE(builtEntry);
    REQUIRE(entry.itemId == "jacket_01");
    REQUIRE(entry.meshIndices == std::vector<std::uint32_t>{1});
    REQUIRE(entry.clothingFits.size() == 1);
    REQUIRE(entry.clothingFits[0].vertexFits.size() == 3);
    REQUIRE(entry.clothingFits[0].targetSourceTopologyId == "makehuman-hm08-v1");
    REQUIRE(entry.clothingFits[0].targetTopologyFingerprint == asset.meshes[0].topologyFingerprint());
    REQUIRE(clothingSkinning.meshIndex == 1);
    REQUIRE(clothingSkinning.vertexCount() == 3);
    const auto interpolated = clothingSkinning.vertexInfluences(1);
    REQUIRE(interpolated.size() == 3);
    REQUIRE(interpolated[0].jointIndex == 0);
    REQUIRE_THAT(interpolated[0].weight, WithinAbs(0.5f, 1e-5f));
    REQUIRE(interpolated[1].jointIndex == 1);
    REQUIRE_THAT(interpolated[1].weight, WithinAbs(0.25f, 1e-5f));
    REQUIRE(interpolated[2].jointIndex == 2);
    REQUIRE_THAT(interpolated[2].weight, WithinAbs(0.25f, 1e-5f));
    REQUIRE_FALSE(entry.clothingFits[0].vertexFits[1].hasSurfaceFrameOffset);
    REQUIRE(entry.clothingFits[0].vertexFits[1].hasMhcloSourceOffset);
    expectVec3Near(entry.clothingFits[0].vertexFits[1].mhcloSourceOffset, glm::vec3{0.01f,0.02f,0.03f});
    REQUIRE(entry.clothingFits[0].hasMhcloScaleReferences);
    REQUIRE(entry.clothingFits[0].mhcloScaleReferences[0].bodyVertexIndices[0] == 0u);
    REQUIRE(entry.clothingFits[0].mhcloScaleReferences[0].bodyVertexIndices[1] == 1u);
    REQUIRE_THAT(entry.clothingFits[0].mhcloScaleReferences[0].referenceDistance, WithinAbs(1.0f, 1e-6f));
    REQUIRE(entry.clothingFits[0].mhcloScaleReferences[1].coordinateAxis == 1u);
    REQUIRE(entry.clothingFits[0].mhcloScaleReferences[2].coordinateAxis == 2u);
    REQUIRE(entry.hiddenFaceGroups.size() == 1);
    REQUIRE(entry.hiddenFaceGroups[0].targetMeshIndex == 0);
    REQUIRE(entry.hiddenFaceGroups[0].firstIndex == 0);
    REQUIRE(entry.hiddenFaceGroups[0].indexCount == 3);
    REQUIRE(entry.hiddenFaceGroups[0].targetTopologyFingerprint == asset.meshes[0].topologyFingerprint());
}

TEST_CASE("MHCLO name metadata terminates an active vertex mapping section", "[mhclo][clothing][compatibility]") {
    AvatarAsset asset;
    asset.nativeManifest.topologyStandard = "makehuman-hm08-v1";
    MeshData body;
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    MeshData clothing;
    clothing.positions = {{0,0,1}, {1,0,1}, {0,1,1}};
    asset.meshes = {body, clothing};

    const std::string mhclo = "basemesh makehuman-hm08-v1\nverts 0\n0\nname Shirt\n1\n2\n";
    AppearanceEntry entry;
    std::string error;
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(
        mhclo, asset, 1, 0, "shirt_01", entry, &error));
    REQUIRE(error.find("mapping records do not match clothing vertex count") != std::string::npos);
}

TEST_CASE("MHCLO importer rejects incomplete mapping and invalid barycentric weights", "[mhclo][clothing]") {
    AvatarAsset asset;
    asset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000c2";
    asset.identity.schemaVersion = "1.0.0";
    asset.nativeManifest.topologyStandard = "makehuman-hm08-v1";
    MeshData body;
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    body.recomputeBoundingBox();
    MeshData clothing = body;
    asset.meshes = {body, clothing};

    AppearanceEntry entry;
    std::string error;
    const std::string tooFew = "verts 0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(tooFew, asset, 1, 0, "bad", entry, &error));
    const std::string badWeights = "verts 0\n0 1 2 0.8 0.8 0.0 0 0 0\n0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(badWeights, asset, 1, 0, "bad", entry, &error));
    const std::string partialScale = "x_scale 0 1 1.0\nverts 0\n0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(partialScale, asset, 1, 0, "bad_scale", entry, &error));
    const std::string duplicateBasemesh = "basemesh makehuman-hm08-v1\nbasemesh makehuman-hm08-v1\nverts 0\n0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(duplicateBasemesh, asset, 1, 0, "duplicate_basemesh", entry, &error));
    const std::string extraBasemeshTokens = "basemesh makehuman-hm08-v1 unexpected\nverts 0\n0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(extraBasemeshTokens, asset, 1, 0, "extra_basemesh", entry, &error));
    const std::string duplicateScale = "x_scale 0 1 1.0\nx_scale 1 2 1.0\ny_scale 0 1 1.0\nz_scale 1 2 1.0\nverts 0\n0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(duplicateScale, asset, 1, 0, "bad_scale", entry, &error));
    const std::string unmappedScale = "x_scale 0 9 1.0\ny_scale 0 1 1.0\nz_scale 1 2 1.0\nverts 0\n0\n0\n";
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(unmappedScale, asset, 1, 0, "bad_scale", entry, &error));
}


TEST_CASE("MHCLO object-space offsets do not require a non-degenerate base triangle", "[mhclo][clothing][offset]") {
    AvatarAsset asset;
    asset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000c4";
    asset.identity.schemaVersion = "1.0.0";
    asset.nativeManifest.topologyStandard = "makehuman-hm08-v1";

    MeshData body;
    body.positions = {{0,0,0}, {1,0,0}, {2,0,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    body.recomputeBoundingBox();
    MeshData clothing;
    clothing.positions = {{0.5f,0.1f,0.2f}};
    clothing.indices = {0,0,0};
    clothing.submeshes = {SubmeshRange{0,3,0}};
    clothing.recomputeBoundingBox();
    asset.meshes = {body, clothing};

    const std::string mhclo = "verts 0\n0 1 2 0.5 0.25 0.25 0.000000001 0 0\n";
    AppearanceEntry entry;
    std::string error;
    REQUIRE(MhcloClothingImporter::buildAppearanceEntry(
        mhclo, asset, 1, 0, "degenerate_offset", entry, &error));
    REQUIRE(entry.clothingFits.size() == 1);
    REQUIRE(entry.clothingFits[0].vertexFits[0].hasMhcloSourceOffset);
    REQUIRE_THAT(entry.clothingFits[0].vertexFits[0].mhcloSourceOffset.x, WithinAbs(1.0e-9f, 1.0e-12f));
    REQUIRE(entry.clothingFits[0].vertexFits[0].mhcloSourceOffset.y == 0.0f);
    REQUIRE(entry.clothingFits[0].vertexFits[0].mhcloSourceOffset.z == 0.0f);
    REQUIRE_FALSE(entry.clothingFits[0].vertexFits[0].hasSurfaceFrameOffset);
}

TEST_CASE("MHCLO delete_verts uses conservative adjacent-face masking", "[mhclo][clothing][mask]") {
    AvatarAsset asset;
    asset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000c3";
    asset.identity.schemaVersion = "1.0.0";
    asset.nativeManifest.topologyStandard = "makehuman-hm08-v1";

    MeshData body;
    body.name = "Body";
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {1,1,0}};
    body.indices = {0,1,2, 2,1,3};
    body.submeshes = {SubmeshRange{0,6,0}};
    body.recomputeBoundingBox();
    MeshData clothing;
    clothing.name = "Jacket";
    clothing.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {1,1,0}};
    clothing.indices = {0,1,2, 2,1,3};
    clothing.submeshes = {SubmeshRange{0,6,0}};
    clothing.recomputeBoundingBox();
    asset.meshes = {body, clothing};

    const std::string mhclo = "verts 0\n0\n1\n2\n3\n\ndelete_verts\n0 - 2\n";
    AppearanceEntry entry;
    std::string error;
    REQUIRE(MhcloClothingImporter::buildAppearanceEntry(
        mhclo, asset, 1, 0, "jacket_boundary", entry, &error));
    // Vertices 1 and 2 also touch the partially covered second triangle.
    // MPFB2 removes them from the whole delete group, leaving no fully hidden face.
    REQUIRE(entry.hiddenFaceGroups.empty());
}

TEST_CASE("AvatarAssetBuilder integrates MHCLO fit, interpolated weights and Body Mask", "[mhclo][builder]") {
    AvatarAssetBuilder builder;
    AssetIdentity identity;
    identity.avatarUuid = "00000000-0000-4000-8000-0000000000c3";
    identity.schemaVersion = "1.0.0";
    builder.setIdentity(identity);
    NativeAvatarManifest manifest;
    manifest.topologyStandard = "makehuman-hm08-v1";
    builder.setNativeManifest(manifest);

    const auto hips = builder.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const auto spine = builder.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const auto head = builder.addJoint("Head", spine, Transform{{0.0f, 0.3f, 0.0f}});
    const auto leftArm = builder.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.2f, 0.0f}});
    const auto leftForearm = builder.addJoint("LeftLowerArm", leftArm, Transform{{0.2f, 0.0f, 0.0f}});
    const auto leftHand = builder.addJoint("LeftHand", leftForearm, Transform{{0.2f, 0.0f, 0.0f}});
    const auto rightArm = builder.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.2f, 0.0f}});
    const auto rightForearm = builder.addJoint("RightLowerArm", rightArm, Transform{{-0.2f, 0.0f, 0.0f}});
    const auto rightHand = builder.addJoint("RightHand", rightForearm, Transform{{-0.2f, 0.0f, 0.0f}});
    const auto leftThigh = builder.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.1f, 0.0f}});
    const auto leftShin = builder.addJoint("LeftLowerLeg", leftThigh, Transform{{0.0f, -0.4f, 0.0f}});
    const auto leftFoot = builder.addJoint("LeftFoot", leftShin, Transform{{0.0f, -0.4f, 0.0f}});
    const auto rightThigh = builder.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.1f, 0.0f}});
    const auto rightShin = builder.addJoint("RightLowerLeg", rightThigh, Transform{{0.0f, -0.4f, 0.0f}});
    const auto rightFoot = builder.addJoint("RightFoot", rightShin, Transform{{0.0f, -0.4f, 0.0f}});
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::Hips, hips));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::Spine, spine));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::Head, head));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::LeftUpperArm, leftArm));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::LeftLowerArm, leftForearm));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::LeftHand, leftHand));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::RightUpperArm, rightArm));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::RightLowerArm, rightForearm));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::RightHand, rightHand));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::LeftUpperLeg, leftThigh));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::LeftLowerLeg, leftShin));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::LeftFoot, leftFoot));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::RightUpperLeg, rightThigh));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::RightLowerLeg, rightShin));
    REQUIRE(builder.bindCanonicalBone(CanonicalBones::RightFoot, rightFoot));

    MaterialData material;
    material.name = "Default";
    builder.addMaterial(material);

    MeshData body;
    body.name = "BaseBody";
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    builder.addMesh(body);

    MeshData clothing;
    clothing.name = "Jacket";
    clothing.positions = {{0,0,0}, {0.5f,0.25f,0}, {1,0,0}};
    clothing.indices = {0,1,2};
    clothing.submeshes = {SubmeshRange{0,3,0}};
    builder.addMesh(clothing);

    SkinningData bodySkinning;
    bodySkinning.meshIndex = 0;
    const std::array<SkinInfluence, 1> bodyInfluence{{{hips, 1.0f}}};
    for (int vertex = 0; vertex < 3; ++vertex) bodySkinning.addVertexInfluences(bodyInfluence);
    builder.addSkinning(std::move(bodySkinning));

    SkinningData originalClothingSkinning;
    originalClothingSkinning.meshIndex = 1;
    const std::array<SkinInfluence, 1> originalClothingInfluence{{{leftArm, 1.0f}}};
    for (int vertex = 0; vertex < 3; ++vertex) originalClothingSkinning.addVertexInfluences(originalClothingInfluence);
    builder.addSkinning(std::move(originalClothingSkinning));

    const std::string mhclo = R"(name jacket
verts 0
0
0 1 2 0.5 0.25 0.25 0.01 0.02 0.03
1

delete_verts
0 - 2
)";
    std::string error;
    REQUIRE(builder.addMhcloClothingBinding(mhclo, 1, 0, "builder_jacket", &error));

    const ImportResult result = builder.build();
    std::string buildDiagnostics;
    for (const auto& diagnostic : result.diagnostics) {
        if (!buildDiagnostics.empty()) buildDiagnostics += "\n";
        buildDiagnostics += diagnostic.code + ": " + diagnostic.message;
    }
    INFO(buildDiagnostics);
    REQUIRE(result.success);
    REQUIRE(result.asset != nullptr);
    REQUIRE(result.asset->appearance.entries.size() == 1);
    REQUIRE(result.asset->appearance.entries[0].clothingFits.size() == 1);
    REQUIRE(result.asset->appearance.entries[0].hiddenFaceGroups.size() == 1);
    REQUIRE(result.asset->skinning.size() == 2);
    REQUIRE(result.asset->skinning[1].meshIndex == 1);
    REQUIRE(result.asset->skinning[1].vertexInfluences(0).size() == 1);
    REQUIRE(result.asset->skinning[1].vertexInfluences(0)[0].jointIndex == hips);

    const AvatarInstance instance = AvatarInstance::create(result.asset, &error);
    REQUIRE(instance.isReady());
    DeformedMeshBuffers garment;
    REQUIRE(instance.evaluateClothingDeformedMesh("builder_jacket", 0, garment));
    REQUIRE(garment.positions.size() == 3);
    REQUIRE(instance.appearanceState().bodyTriangleMask(0)[0] == 1u);
}


TEST_CASE("MHCLO existing-GLB binding rejects unverified body vertex identity", "[mhclo][glb][topology]") {
    AvatarAsset source;
    source.meshes.resize(2);
    source.meshes[0].name = "Clothing";
    source.meshes[0].positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    source.meshes[1].name = "Body";
    source.meshes[1].positions = {{0,0,0}, {1,0,0}, {0,1,0}};

    AvatarAssetBuilder builder(source);
    std::string error;
    REQUIRE_FALSE(builder.addMhcloClothingBindingFromFiles(
        "unused.mhclo", "default_no_toes", 0, 1, "unverified_glb_garment", &error));
    REQUIRE(error.find("body sourceTopologyId") != std::string::npos);

    source.meshes[1].sourceTopologyId = "hm08";
    source.meshes[1].sourceTopologyVersion = "1.0";
    source.meshes[1].sourceVertexCount = 3;
    source.meshes[1].sourceVertexIndices = {0, 1, 2};
    AvatarAssetBuilder bodyMappedBuilder(source);
    error.clear();
    REQUIRE_FALSE(bodyMappedBuilder.addMhcloClothingBindingFromFiles(
        "unused.mhclo", "default_no_toes", 0, 1, "unmapped_glb_garment", &error));
    REQUIRE(error.find("clothing sourceTopologyId") != std::string::npos);

    source.meshes[0].sourceTopologyId = "female_casualsuit01";
    source.meshes[0].sourceTopologyVersion = "1.0";
    source.meshes[0].sourceVertexCount = 3;
    source.meshes[0].sourceVertexIndices = {0, 1, 2};
    AvatarAssetBuilder fullyMappedBuilder(source);
    error.clear();
    REQUIRE_FALSE(fullyMappedBuilder.addMhcloClothingBindingFromFiles(
        "unused.mhclo", "default_no_toes", 0, 1, "mapped_glb_garment", &error));
    REQUIRE(error.find("Failed to read MHCLO file") != std::string::npos);
}

TEST_CASE("MHCLO garment refit rebuilds tangent direction and handedness from UV0", "[mhclo][tangent]") {
    AvatarAssetBuilder builder;
    AssetIdentity identity;
    identity.avatarUuid = "00000000-0000-4000-8000-0000000000c4";
    identity.schemaVersion = "1.0.0";
    builder.setIdentity(identity);
    NativeAvatarManifest manifest;
    manifest.topologyStandard = "makehuman-hm08-v1";
    builder.setNativeManifest(manifest);

    MaterialData material;
    material.name = "Garment";
    builder.addMaterial(material);

    MeshData body;
    body.name = "BaseBody";
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    builder.addMesh(body);

    MeshData clothing;
    clothing.name = "TangentTestGarment";
    clothing.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    clothing.normals = {{0,0,1}, {0,0,1}, {0,0,1}};
    clothing.tangents = {{1,0,0,1}, {1,0,0,1}, {1,0,0,1}};
    clothing.texCoords0 = {{0,0}, {1,0}, {0,1}};
    clothing.indices = {0,1,2};
    clothing.submeshes = {SubmeshRange{0,3,0}};
    builder.addMesh(clothing);

    const std::string mhclo = R"(name tangent_test
verts 0
0
0 1 2 0 1 0 0 0 1
2
)";
    std::string error;
    REQUIRE(builder.addMhcloClothingBinding(mhclo, 1, 0, "tangent_test", &error));
    const ImportResult result = builder.build();
    REQUIRE(result.success);
    REQUIRE(result.asset != nullptr);

    const AvatarInstance instance = AvatarInstance::create(result.asset, &error);
    REQUIRE(instance.isReady());
    DeformedMeshBuffers garment;
    REQUIRE(instance.evaluateClothingDeformedMesh("tangent_test", 0, garment));
    REQUIRE(garment.tangents.size() == 3);
    REQUIRE(garment.tangents[0].z > 0.5f);
    REQUIRE(garment.tangents[0].x > 0.5f);
    REQUIRE_THAT(std::abs(garment.tangents[0].w), WithinAbs(1.0f, 1e-4f));
}


TEST_CASE("MHW custom garment weights replace matching interpolated bone groups", "[mhw][clothing]") {
    SkeletonDefinition skeleton;
    const Transform bind{};
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, bind);
    const auto arm = skeleton.addJoint("LeftUpperArm", hips, bind);
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));
    REQUIRE(canonical.bind(CanonicalBones::LeftUpperArm, arm));

    SkinningData skin;
    skin.meshIndex = 4;
    const std::array<SkinInfluence, 2> initial{{{hips, 0.5f}, {arm, 0.5f}}};
    skin.addVertexInfluences(initial);
    skin.addVertexInfluences(initial);
    skin.addVertexInfluences(initial);

    const std::string mhw = R"({
        "version": 110,
        "description": "garment override",
        "weights": {
            "LeftUpperArm": [[0, 0.8], [1, 0.25]],
            "mhmask-preserve-volume": [],
            "unknown-group": [[2, 1.0]]
        }
    })";
    MhwImportStats stats;
    std::string error;
    REQUIRE(MhwWeightsImporter::applyOverrides(mhw, 3, skeleton, canonical, skin, &stats, &error));
    REQUIRE(stats.appliedGroups == 1);
    REQUIRE(stats.ignoredGroups == 2);
    REQUIRE(stats.assignedVertices == 2);
    REQUIRE(skin.vertexInfluences(0).size() == 2);
    REQUIRE(skin.vertexInfluences(1).size() == 2);
    REQUIRE(skin.vertexInfluences(2).size() == 1);
    REQUIRE(skin.vertexInfluences(0)[0].jointIndex == hips);
    REQUIRE_THAT(skin.vertexInfluences(0)[1].weight, WithinAbs(0.8f, 1e-5f));
    REQUIRE_THAT(skin.vertexInfluences(1)[1].weight, WithinAbs(0.25f, 1e-5f));
    REQUIRE_THAT(skin.vertexInfluences(2)[0].weight, WithinAbs(0.5f, 1e-5f));
    REQUIRE(skin.vertexInfluences(2)[0].jointIndex == hips);

    const std::string laterRigSpecificLayer = R"({
        "weights": {
            "LeftUpperArm": [[1, 0.9], [2, 0.3]]
        }
    })";
    REQUIRE(MhwWeightsImporter::applyOverrides(
        laterRigSpecificLayer, 3, skeleton, canonical, skin, &stats, &error));
    REQUIRE(stats.appliedGroups == 1);
    REQUIRE(skin.vertexInfluences(0).size() == 1);
    REQUIRE(skin.vertexInfluences(1).size() == 2);
    REQUIRE(skin.vertexInfluences(2).size() == 2);
    REQUIRE_THAT(skin.vertexInfluences(0)[0].weight, WithinAbs(0.5f, 1e-5f));
    REQUIRE_THAT(skin.vertexInfluences(1)[1].weight, WithinAbs(0.9f, 1e-5f));
    REQUIRE_THAT(skin.vertexInfluences(2)[1].weight, WithinAbs(0.3f, 1e-5f));
}



TEST_CASE("MHW empty bone groups clear inherited interpolated weights", "[mhw][clothing][replacement]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    const auto arm = skeleton.addJoint("LeftUpperArm", hips, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));
    REQUIRE(canonical.bind(CanonicalBones::LeftUpperArm, arm));

    SkinningData skin;
    const std::array<SkinInfluence, 2> initial{{{hips, 0.4f}, {arm, 0.6f}}};
    skin.addVertexInfluences(initial);
    const std::string mhw = R"({"weights":{"LeftUpperArm":[]}})";
    MhwImportStats stats;
    std::string error;
    REQUIRE(MhwWeightsImporter::applyOverrides(mhw, 1, skeleton, canonical, skin, &stats, &error));
    REQUIRE(stats.appliedGroups == 1);
    REQUIRE(stats.assignedVertices == 0);
    REQUIRE(skin.vertexInfluences(0).size() == 1);
    REQUIRE(skin.vertexInfluences(0)[0].jointIndex == hips);
    REQUIRE_THAT(skin.vertexInfluences(0)[0].weight, WithinAbs(0.4f, 1e-5f));
}

TEST_CASE("MHW non-bone groups are preserved in SkinningData extensions", "[mhw][clothing][extensions]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));

    SkinningData skin;
    const std::array<SkinInfluence, 1> initial{{{hips, 1.0f}}};
    skin.addVertexInfluences(initial);
    std::string error;
    MhwImportStats stats;
    const std::string firstLayer =
        R"({"weights":{"mhmask-preserve-volume":[[0,0.75]],"custom-cloth-mask":[[0,0.25]]}})";
    REQUIRE(MhwWeightsImporter::applyOverrides(firstLayer, 1, skeleton, canonical, skin, &stats, &error));
    REQUIRE(stats.ignoredGroups == 2);
    const auto extension = skin.extensions.find("MPFB_mhw");
    REQUIRE(extension != skin.extensions.end());
    const auto* root = std::get_if<ExtensionValue::Object>(&extension->second.data);
    REQUIRE(root != nullptr);
    const auto groupsIt = root->find("groups");
    REQUIRE(groupsIt != root->end());
    const auto* groups = std::get_if<ExtensionValue::Object>(&groupsIt->second.data);
    REQUIRE(groups != nullptr);
    REQUIRE(groups->contains("mhmask-preserve-volume"));
    REQUIRE(groups->contains("custom-cloth-mask"));
    const auto* maskEntries = std::get_if<ExtensionValue::Array>(&groups->at("mhmask-preserve-volume").data);
    REQUIRE(maskEntries != nullptr);
    REQUIRE(maskEntries->size() == 1);

    // An empty later group replaces, rather than appends to, the earlier layer.
    REQUIRE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"mhmask-preserve-volume":[]}})", 1, skeleton, canonical, skin, &stats, &error));
    const auto* updatedRoot = std::get_if<ExtensionValue::Object>(&skin.extensions.at("MPFB_mhw").data);
    REQUIRE(updatedRoot != nullptr);
    const auto* updatedGroups = std::get_if<ExtensionValue::Object>(&updatedRoot->at("groups").data);
    REQUIRE(updatedGroups != nullptr);
    const auto* updatedMask = std::get_if<ExtensionValue::Array>(&updatedGroups->at("mhmask-preserve-volume").data);
    REQUIRE(updatedMask != nullptr);
    REQUIRE(updatedMask->empty());
    REQUIRE(updatedGroups->contains("custom-cloth-mask"));
    REQUIRE(MhwWeightsImporter::normalizeFinalWeights(1, skin, &error));
    REQUIRE(skin.extensions.contains("MPFB_mhw"));
}

TEST_CASE("MHW duplicate vertex records accumulate like MPFB2", "[mhw][clothing][duplicates]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));

    SkinningData skin;
    const std::array<SkinInfluence, 1> initial{{{hips, 1.0f}}};
    skin.addVertexInfluences(initial);
    MhwImportStats stats;
    std::string error;
    const std::string mhw = R"({"weights":{"Hips":[[0,0.2],[0,0.3],[0,0.0]]}})";
    REQUIRE(MhwWeightsImporter::applyOverrides(mhw, 1, skeleton, canonical, skin, &stats, &error));
    REQUIRE(stats.appliedGroups == 1);
    REQUIRE(stats.assignedVertices == 1);
    REQUIRE(skin.vertexInfluences(0).size() == 1);
    REQUIRE_THAT(skin.vertexInfluences(0)[0].weight, WithinAbs(0.5f, 1e-6f));
}

TEST_CASE("MHW source aliases mapped to one bone are combined", "[mhw][clothing][aliases]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));

    SkinningData skin;
    const std::array<SkinInfluence, 1> initial{{{hips, 1.0f}}};
    skin.addVertexInfluences(initial);
    MhwImportStats stats;
    std::string error;
    const std::string mhw =
        R"({"weights":{"Hips":[[0,0.2]],"DEF-Hips":[[0,0.3]]}})";
    REQUIRE(MhwWeightsImporter::applyOverrides(mhw, 1, skeleton, canonical, skin, &stats, &error));
    REQUIRE(stats.appliedGroups == 2);
    REQUIRE(stats.assignedVertices == 1);
    REQUIRE(skin.vertexInfluences(0).size() == 1);
    REQUIRE(skin.vertexInfluences(0)[0].jointIndex == hips);
    REQUIRE_THAT(skin.vertexInfluences(0)[0].weight, WithinAbs(0.5f, 1e-6f));
}

TEST_CASE("MHW overrides preserve signed MHCLO interpolation and normalize affine weights", "[mhw][clothing][signed]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    const auto arm = skeleton.addJoint("LeftUpperArm", hips, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));
    REQUIRE(canonical.bind(CanonicalBones::LeftUpperArm, arm));

    SkinningData skin;
    skin.meshIndex = 0;
    skin.allowSignedWeights = true;
    const std::array<SkinInfluence, 2> initial{{{hips, -0.2f}, {arm, 1.2f}}};
    skin.addVertexInfluences(initial);
    const std::string mhw = R"({"weights":{"LeftUpperArm":[[0,0.5]]}})";
    std::string error;
    REQUIRE(MhwWeightsImporter::applyOverrides(mhw, 1, skeleton, canonical, skin, nullptr, &error));
    REQUIRE(skin.allowSignedWeights);
    const auto influences = skin.vertexInfluences(0);
    REQUIRE(influences.size() == 2);
    REQUIRE_THAT(influences[0].weight, WithinAbs(-0.2f, 1e-5f));
    REQUIRE_THAT(influences[1].weight, WithinAbs(0.5f, 1e-5f));
    REQUIRE(MhwWeightsImporter::normalizeFinalWeights(1, skin, &error));
    const auto normalized = skin.vertexInfluences(0);
    REQUIRE_THAT(normalized[0].weight, WithinAbs(-2.0f / 3.0f, 1e-5f));
    REQUIRE_THAT(normalized[1].weight, WithinAbs(5.0f / 3.0f, 1e-5f));
    REQUIRE_THAT(normalized[0].weight + normalized[1].weight, WithinAbs(1.0f, 1e-5f));
}



TEST_CASE("MHW sidecar layers may temporarily clear a vertex before a later layer restores it", "[mhw][clothing][layers]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    const auto arm = skeleton.addJoint("LeftUpperArm", hips, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));
    REQUIRE(canonical.bind(CanonicalBones::LeftUpperArm, arm));

    SkinningData skin;
    skin.meshIndex = 2;
    const std::array<SkinInfluence, 1> armOnly{{{arm, 1.0f}}};
    skin.addVertexInfluences(armOnly);
    skin.addVertexInfluences(armOnly);
    std::string error;
    const std::string firstLayer = R"({"weights":{"LeftUpperArm":[[0,0.5]]}})";
    const std::string secondLayer = R"({"weights":{"Hips":[[1,0.7]]}})";
    REQUIRE(MhwWeightsImporter::applyOverrides(firstLayer, 2, skeleton, canonical, skin, nullptr, &error));
    REQUIRE(skin.vertexInfluences(1).empty());
    REQUIRE(MhwWeightsImporter::applyOverrides(secondLayer, 2, skeleton, canonical, skin, nullptr, &error));
    REQUIRE(skin.vertexInfluences(1).size() == 1);
    REQUIRE(MhwWeightsImporter::normalizeFinalWeights(2, skin, &error));
    REQUIRE_THAT(skin.vertexInfluences(0)[0].weight, WithinAbs(1.0f, 1e-5f));
    REQUIRE_THAT(skin.vertexInfluences(1)[0].weight, WithinAbs(1.0f, 1e-5f));
}

TEST_CASE("MHW importer rejects invalid vertex indices and weights", "[mhw][clothing]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));
    SkinningData skin;
    skin.meshIndex = 0;
    const std::array<SkinInfluence, 1> initial{{{hips, 1.0f}}};
    skin.addVertexInfluences(initial);
    std::string error;
    REQUIRE_FALSE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"Hips":[[2,1.0]]}})", 1, skeleton, canonical, skin, nullptr, &error));
    REQUIRE_FALSE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"Hips":[[0,1.5]]}})", 1, skeleton, canonical, skin, nullptr, &error));
    REQUIRE_FALSE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"mhmask-preserve-volume":[[2,0.5]]}})", 1, skeleton, canonical, skin, nullptr, &error));
}


TEST_CASE("MHW sidecar resolver follows MPFB2 precedence and rig fallbacks", "[mhw][sidecar]") {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / "uvw_mhw_sidecar_resolver_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    const auto mhclo = root / "jacket.mhclo";
    const auto common = root / "jacket.mhw";
    const auto force = root / "jacket.force.mhw";
    const auto rigify = root / "jacket.rigify.human_toes.mhw";

    const auto touch = [](const fs::path& path) {
        std::ofstream stream(path);
        stream << "{\"weights\":{}}";
    };

    touch(common);
    touch(force);
    touch(rigify);
    auto resolved = MhwSidecarResolver::resolveExisting(mhclo, "rigify_generated.human");
    REQUIRE(resolved.size() == 3);
    REQUIRE(resolved[0].filename() == "jacket.mhw");
    REQUIRE(resolved[1].filename() == "jacket.force.mhw");
    REQUIRE(resolved[2].filename() == "jacket.rigify.human_toes.mhw");

    fs::remove(rigify, ec);
    const auto fallback = root / "jacket.rigify.human.mhw";
    touch(fallback);
    resolved = MhwSidecarResolver::resolveExisting(mhclo, "rigify.human_toes");
    REQUIRE(resolved.size() == 3);
    REQUIRE(resolved.back().filename() == "jacket.rigify.human.mhw");

    resolved = MhwSidecarResolver::resolveExisting(mhclo, "unknown");
    REQUIRE(resolved.size() == 2);

    REQUIRE_FALSE(MhwSidecarResolver::isValidRigType("../outside"));
    REQUIRE_FALSE(MhwSidecarResolver::isValidRigType("rigify\\\\..\\\\outside"));
    REQUIRE(MhwSidecarResolver::isValidRigType("rigify.human_toes"));
    resolved = MhwSidecarResolver::resolveExisting(mhclo, "../outside");
    REQUIRE(resolved.size() == 2);
    REQUIRE(resolved[0].filename() == "jacket.mhw");
    REQUIRE(resolved[1].filename() == "jacket.force.mhw");

    fs::remove(fallback, ec);
    const auto defaultWeights = root / "jacket.default.mhw";
    touch(defaultWeights);
    resolved = MhwSidecarResolver::resolveExisting(mhclo, "default_no_toes");
    REQUIRE(resolved.size() == 3);
    REQUIRE(resolved.back().filename() == "jacket.default.mhw");
    fs::remove_all(root, ec);
}


TEST_CASE("MHCLO file entry imports companion OBJ and MHMAT into the existing AvatarAsset", "[mhclo][obj][mhmat][builder]") {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / "uvw_mhclo_companion_asset_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);

    {
        std::ofstream obj(root / "jacket.obj");
        obj << R"(o Jacket
v 0 0 0
v 1 0 0
v 1 1 0
v 0 1 0
vt 0 0
vt 1 0
vt 1 1
vt 0 1
vn 0 0 1
usemtl OBJFallback
f 1/1/1 2/2/1 3/3/1 4/4/1
)";
    }
    {
        std::ofstream mhmat(root / "jacket.mhmat");
        mhmat << R"(name JacketMaterial
diffuseColor 0.7 0.4 0.2
metallic 0.1
roughness 0.65
diffuseTexture jacket_albedo.png
normalmapTexture jacket_normal.png
backfaceCull false
)";
    }
    {
        std::ofstream texture(root / "jacket_albedo.png", std::ios::binary);
        texture << "placeholder";
        std::ofstream normal(root / "jacket_normal.png", std::ios::binary);
        normal << "placeholder";
    }
    {
        std::ofstream mhclo(root / "jacket.mhclo");
        mhclo << R"(name jacket
obj_file jacket.obj
material jacket.mhmat
verts 0
0
1
2
0
)";
    }

    AvatarAssetBuilder builder;
    AssetIdentity identity;
    identity.avatarUuid = "00000000-0000-4000-8000-0000000000d1";
    builder.setIdentity(identity);
    NativeAvatarManifest manifest;
    manifest.topologyStandard = "makehuman-hm08-v1";
    builder.setNativeManifest(manifest);

    MaterialData bodyMaterial;
    bodyMaterial.name = "Body";
    builder.addMaterial(bodyMaterial);
    MeshData body;
    body.name = "BodyMesh";
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    builder.addMesh(body);

    std::uint32_t garmentMeshIndex = 999;
    std::string error;
    REQUIRE(builder.addMhcloClothingAssetFromFiles(
        root / "jacket.mhclo", "default", 0, "jacket_item",
        &garmentMeshIndex, &error));
    REQUIRE(garmentMeshIndex == 1);

    const ImportResult result = builder.build();
    REQUIRE(result.success);
    REQUIRE(result.asset != nullptr);
    REQUIRE(result.asset->meshes.size() == 2);
    REQUIRE(result.asset->meshes[1].name == "jacket");
    REQUIRE(result.asset->meshes[1].positions.size() == 4);
    REQUIRE(result.asset->meshes[1].indices.size() == 6);
    REQUIRE(result.asset->materials.size() == 2);
    REQUIRE(result.asset->materials[1].name == "JacketMaterial");
    REQUIRE(result.asset->materials[1].semanticRole == MaterialSemanticRole::Clothing);
    REQUIRE_THAT(result.asset->materials[1].baseColorFactor.r, WithinAbs(0.7f, 1e-5f));
    REQUIRE_THAT(result.asset->materials[1].roughnessFactor, WithinAbs(0.65f, 1e-5f));
    REQUIRE(result.asset->materials[1].doubleSided);
    REQUIRE(result.asset->materials[1].baseColorTexture.resourceId.find("jacket_albedo.png") != std::string::npos);
    REQUIRE(result.asset->materials[1].normalTexture.resourceId.find("jacket_normal.png") != std::string::npos);
    REQUIRE(result.asset->resources.size() == 2);
    REQUIRE(result.asset->meshes[1].submeshes[0].materialIndex == 1);
    REQUIRE(result.asset->appearance.entries.size() == 1);
    REQUIRE(result.asset->appearance.entries[0].meshIndices == std::vector<std::uint32_t>{1});
    REQUIRE(result.asset->appearance.entries[0].clothingFits.size() == 1);

    fs::remove_all(root, ec);
}

TEST_CASE("MHCLO file import rolls back appended resources when MHW cannot be applied", "[mhclo][mhw][builder][transaction]") {
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / "uvw_mhclo_mhw_rollback_test";
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
    {
        std::ofstream obj(root / "jacket.obj");
        obj << "o Jacket\nv 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    }
    {
        std::ofstream mhclo(root / "jacket.mhclo");
        mhclo << "name jacket\nobj_file jacket.obj\nverts 0\n0\n1\n2\n";
    }
    {
        std::ofstream mhw(root / "jacket.mhw");
        mhw << R"({"weights":{"Hips":[[0,1.0]]}})";
    }

    AvatarAssetBuilder builder;
    AssetIdentity identity;
    identity.avatarUuid = "00000000-0000-4000-8000-0000000000d2";
    identity.schemaVersion = "1.0.0";
    builder.setIdentity(identity);
    NativeAvatarManifest manifest;
    manifest.topologyStandard = "makehuman-hm08-v1";
    builder.setNativeManifest(manifest);
    MaterialData bodyMaterial;
    bodyMaterial.name = "Body";
    builder.addMaterial(bodyMaterial);
    MeshData body;
    body.name = "Body";
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.indices = {0,1,2};
    body.submeshes = {SubmeshRange{0,3,0}};
    builder.addMesh(body);

    std::uint32_t meshIndex = 77;
    std::string error;
    REQUIRE_FALSE(builder.addMhcloClothingAssetFromFiles(
        root / "jacket.mhclo", "default", 0, "jacket_item", &meshIndex, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(meshIndex == 77);

    const ImportResult unchanged = builder.build();
    REQUIRE(unchanged.success);
    REQUIRE(unchanged.asset != nullptr);
    REQUIRE(unchanged.asset->meshes.size() == 1);
    REQUIRE(unchanged.asset->materials.size() == 1);
    REQUIRE(unchanged.asset->skinning.empty());
    REQUIRE(unchanged.asset->appearance.entries.empty());
    fs::remove_all(root, ec);
}

TEST_CASE("MHCLO companion resource paths cannot escape their owning directories", "[mhclo][paths][security]") {
    namespace fs = std::filesystem;
    const auto temp = fs::temp_directory_path();

    const auto runRejectedImport = [&](const std::string& suffix,
        const std::string& objReference,
        const std::string& materialReference,
        const std::string& materialTexture) {
        const auto root = temp / ("uvw_mhclo_path_safety_" + suffix);
        std::error_code ec;
        fs::remove_all(root, ec);
        fs::create_directories(root);

        // The outside target exists deliberately: rejection must be based on
        // containment, not merely on the referenced file being absent.
        const auto outsideName = "uvw_mhclo_escape_" + suffix;
        {
            std::ofstream outside(temp / outsideName, std::ios::binary);
            if (suffix == "obj") {
                outside << "o Outside\\nv 0 0 0\\nv 1 0 0\\nv 1 1 0\\nv 0 1 0\\nf 1 2 3 4\\n";
            } else if (suffix == "material") {
                outside << "name OutsideMaterial\\ndiffuseColor 0.5 0.5 0.5\\n";
            } else {
                outside << "placeholder image bytes";
            }
        }
        {
            std::ofstream obj(root / "garment.obj");
            obj << "o Garment\\nv 0 0 0\\nv 1 0 0\\nv 1 1 0\\nv 0 1 0\\nf 1 2 3 4\\n";
        }
        if (!materialReference.empty() && materialReference == "garment.mhmat") {
            std::ofstream mhmat(root / "garment.mhmat");
            mhmat << "name GarmentMaterial\n";
            if (!materialTexture.empty()) mhmat << "diffuseTexture " << materialTexture << "\n";
        }
        {
            std::ofstream mhclo(root / "garment.mhclo");
            mhclo << "name garment\nobj_file " << objReference << "\n";
            if (!materialReference.empty()) mhclo << "material " << materialReference << "\n";
            mhclo << "verts 0\n0\n1\n2\n0\n";
        }

        AvatarAssetBuilder builder;
        AssetIdentity identity;
        identity.avatarUuid = "00000000-0000-4000-8000-0000000000d2";
        builder.setIdentity(identity);
        NativeAvatarManifest manifest;
        manifest.topologyStandard = "makehuman-hm08-v1";
        builder.setNativeManifest(manifest);
        MaterialData bodyMaterial;
        bodyMaterial.name = "Body";
        builder.addMaterial(bodyMaterial);
        MeshData body;
        body.name = "Body";
        body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
        body.indices = {0,1,2};
        body.submeshes = {SubmeshRange{0,3,0}};
        body.recomputeBoundingBox();
        builder.addMesh(body);

        std::uint32_t meshIndex = 77;
        std::string error;
        REQUIRE_FALSE(builder.addMhcloClothingAssetFromFiles(
            root / "garment.mhclo", "default", 0, "garment_item", &meshIndex, &error));
        REQUIRE_FALSE(error.empty());
        REQUIRE(meshIndex == 77);
        const ImportResult unchanged = builder.build();
        REQUIRE(unchanged.success);
        REQUIRE(unchanged.asset != nullptr);
        REQUIRE(unchanged.asset->meshes.size() == 1);
        REQUIRE(unchanged.asset->materials.size() == 1);
        REQUIRE(unchanged.asset->resources.empty());
        REQUIRE(unchanged.asset->appearance.entries.empty());

        fs::remove_all(root, ec);
        fs::remove(temp / outsideName, ec);
    };

    runRejectedImport("obj", "../uvw_mhclo_escape_obj", "", "");
    runRejectedImport("material", "garment.obj", "../uvw_mhclo_escape_material", "");
    runRejectedImport("texture", "garment.obj", "garment.mhmat", "../uvw_mhclo_escape_texture");
}

TEST_CASE("MHCLO supports signed extrapolated barycentric weights from better_socks_low", "[clothing][mhclo][regression]") {
    AvatarAssetBuilder builder;
    builder.setOrigin(AvatarOrigin::NativeMakeHuman);
    builder.setIdentity({"00000000-0000-4000-8000-0000000000b8", "1.0.0", "1.0.0", "1.0.0"});
    builder.setMetadata({"SignedWeightTest", "Test", "CC0", {}});
    builder.setNativeManifest({"signed_test", "hm08", "1.0", "1.0"});
    const JointIndex hips = builder.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex spine = builder.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex head = builder.addJoint("Head", spine, Transform{{0.0f, 0.3f, 0.0f}});
    const JointIndex lua = builder.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.2f, 0.0f}});
    const JointIndex lla = builder.addJoint("LeftLowerArm", lua, Transform{{0.2f, 0.0f, 0.0f}});
    const JointIndex lh = builder.addJoint("LeftHand", lla, Transform{{0.2f, 0.0f, 0.0f}});
    const JointIndex rua = builder.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.2f, 0.0f}});
    const JointIndex rla = builder.addJoint("RightLowerArm", rua, Transform{{-0.2f, 0.0f, 0.0f}});
    const JointIndex rh = builder.addJoint("RightHand", rla, Transform{{-0.2f, 0.0f, 0.0f}});
    const JointIndex lul = builder.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.1f, 0.0f}});
    const JointIndex lll = builder.addJoint("LeftLowerLeg", lul, Transform{{0.0f, -0.4f, 0.0f}});
    const JointIndex lf = builder.addJoint("LeftFoot", lll, Transform{{0.0f, -0.4f, 0.0f}});
    const JointIndex rul = builder.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.1f, 0.0f}});
    const JointIndex rll = builder.addJoint("RightLowerLeg", rul, Transform{{0.0f, -0.4f, 0.0f}});
    const JointIndex rf = builder.addJoint("RightFoot", rll, Transform{{0.0f, -0.4f, 0.0f}});
    builder.bindCanonicalBone(CanonicalBones::Hips, hips);
    builder.bindCanonicalBone(CanonicalBones::Spine, spine);
    builder.bindCanonicalBone(CanonicalBones::Head, head);
    builder.bindCanonicalBone(CanonicalBones::LeftUpperArm, lua);
    builder.bindCanonicalBone(CanonicalBones::LeftLowerArm, lla);
    builder.bindCanonicalBone(CanonicalBones::LeftHand, lh);
    builder.bindCanonicalBone(CanonicalBones::RightUpperArm, rua);
    builder.bindCanonicalBone(CanonicalBones::RightLowerArm, rla);
    builder.bindCanonicalBone(CanonicalBones::RightHand, rh);
    builder.bindCanonicalBone(CanonicalBones::LeftUpperLeg, lul);
    builder.bindCanonicalBone(CanonicalBones::LeftLowerLeg, lll);
    builder.bindCanonicalBone(CanonicalBones::LeftFoot, lf);
    builder.bindCanonicalBone(CanonicalBones::RightUpperLeg, rul);
    builder.bindCanonicalBone(CanonicalBones::RightLowerLeg, rll);
    builder.bindCanonicalBone(CanonicalBones::RightFoot, rf);
    MaterialData mat; mat.name = "BodyMat";
    builder.addMaterial(mat);
    MeshData body; body.name = "Body";
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    body.normals = {{0,0,1}, {0,0,1}, {0,0,1}};
    body.indices = {0, 1, 2};
    body.submeshes = {SubmeshRange{0, 3, 0}};
    body.recomputeBoundingBox();
    builder.addMesh(body);
    SkinningData bodySkin; bodySkin.meshIndex = 0;
    const SkinInfluence inf0[1] = {{hips, 1.0f}};
    const SkinInfluence inf1[1] = {{spine, 1.0f}};
    const SkinInfluence inf2[1] = {{hips, 1.0f}};
    bodySkin.addVertexInfluences(inf0);
    bodySkin.addVertexInfluences(inf1);
    bodySkin.addVertexInfluences(inf2);
    builder.addSkinning(bodySkin);
    MeshData cloth; cloth.name = "Socks";
    cloth.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    cloth.normals = {{0,0,1}, {0,0,1}, {0,0,1}};
    cloth.indices = {0, 1, 2};
    cloth.submeshes = {SubmeshRange{0, 3, 0}};
    cloth.recomputeBoundingBox();
    builder.addMesh(cloth);
    const std::string mhclo =
        "basemesh hm08\n"
        "name better_socks_signed_test\n"
        "verts 0\n"
        "0 1 2 0.9681 -0.0192 0.0511 0.0068 0.0026 0.0145\n"
        "1 0 2 -0.0216 0.0143 1.0072 0.0066 0.0014 0.0064\n"
        "0 1 2 0.5 0.5 0.0 0.0 0.0 0.0\n";

    std::string err;
    REQUIRE(builder.addMhcloClothingBinding(mhclo, 1, 0, "socks_signed", &err));
    const ImportResult res = builder.build();
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);
    const auto& fit = res.asset->appearance.entries[0].clothingFits[0];
    REQUIRE_THAT(fit.vertexFits[0].weights[1], WithinAbs(-0.0192f, 1e-6f));
    REQUIRE_THAT(fit.vertexFits[1].weights[2], WithinAbs(1.0072f, 1e-6f));

    // Signed barycentric extrapolation must remain an affine signed LBS combination.
    REQUIRE(res.asset->skinning.size() == 2);
    const auto& garmentSkin = res.asset->skinning[1];
    REQUIRE(garmentSkin.allowSignedWeights);
    const auto firstVertexInfluences = garmentSkin.vertexInfluences(0);
    REQUIRE(firstVertexInfluences.size() == 2);
    float firstWeightSum = 0.0f;
    bool sawNegative = false;
    bool sawAboveOne = false;
    for (const auto& inf : firstVertexInfluences) {
        firstWeightSum += inf.weight;
        sawNegative = sawNegative || inf.weight < 0.0f;
        sawAboveOne = sawAboveOne || inf.weight > 1.0f;
    }
    REQUIRE(sawNegative);
    REQUIRE(sawAboveOne);
    REQUIRE_THAT(firstWeightSum, WithinAbs(1.0f, 1e-4f));
    REQUIRE(AvatarAssetValidator::validate(*res.asset).valid);

    AvatarInstance inst = AvatarInstance::create(res.asset);
    REQUIRE(inst.isReady());
    std::vector<glm::vec3> positions;
    REQUIRE(inst.evaluateClothingPositions("socks_signed", 0, positions));
    REQUIRE(positions.size() == 3);
    DeformedMeshBuffers deformedGarment;
    REQUIRE(inst.evaluateClothingDeformedMesh("socks_signed", 0, deformedGarment));
    REQUIRE(deformedGarment.positions.size() == 3);
}

TEST_CASE("MHCLO maps split body meshes via sourceVertexIndices and fails closed on topology mismatch", "[clothing][mhclo][topology]") {
    AvatarAssetBuilder builder;
    builder.setOrigin(AvatarOrigin::NativeMakeHuman);
    builder.setIdentity({"00000000-0000-4000-8000-0000000000b9", "1.0.0", "1.0.0", "1.0.0"});
    builder.setMetadata({"SplitTopoTest", "Test", "CC0", {}});
    builder.setNativeManifest({"signed_test", "hm08", "1.0", "1.0"});
    const JointIndex hips = builder.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 1.0f, 0.0f}});
    const JointIndex spine = builder.addJoint("Spine", hips, Transform{{0.0f, 0.2f, 0.0f}});
    const JointIndex head = builder.addJoint("Head", spine, Transform{{0.0f, 0.3f, 0.0f}});
    const JointIndex lua = builder.addJoint("LeftUpperArm", spine, Transform{{0.2f, 0.2f, 0.0f}});
    const JointIndex lla = builder.addJoint("LeftLowerArm", lua, Transform{{0.2f, 0.0f, 0.0f}});
    const JointIndex lh = builder.addJoint("LeftHand", lla, Transform{{0.2f, 0.0f, 0.0f}});
    const JointIndex rua = builder.addJoint("RightUpperArm", spine, Transform{{-0.2f, 0.2f, 0.0f}});
    const JointIndex rla = builder.addJoint("RightLowerArm", rua, Transform{{-0.2f, 0.0f, 0.0f}});
    const JointIndex rh = builder.addJoint("RightHand", rla, Transform{{-0.2f, 0.0f, 0.0f}});
    const JointIndex lul = builder.addJoint("LeftUpperLeg", hips, Transform{{0.1f, -0.1f, 0.0f}});
    const JointIndex lll = builder.addJoint("LeftLowerLeg", lul, Transform{{0.0f, -0.4f, 0.0f}});
    const JointIndex lf = builder.addJoint("LeftFoot", lll, Transform{{0.0f, -0.4f, 0.0f}});
    const JointIndex rul = builder.addJoint("RightUpperLeg", hips, Transform{{-0.1f, -0.1f, 0.0f}});
    const JointIndex rll = builder.addJoint("RightLowerLeg", rul, Transform{{0.0f, -0.4f, 0.0f}});
    const JointIndex rf = builder.addJoint("RightFoot", rll, Transform{{0.0f, -0.4f, 0.0f}});
    builder.bindCanonicalBone(CanonicalBones::Hips, hips);
    builder.bindCanonicalBone(CanonicalBones::Spine, spine);
    builder.bindCanonicalBone(CanonicalBones::Head, head);
    builder.bindCanonicalBone(CanonicalBones::LeftUpperArm, lua);
    builder.bindCanonicalBone(CanonicalBones::LeftLowerArm, lla);
    builder.bindCanonicalBone(CanonicalBones::LeftHand, lh);
    builder.bindCanonicalBone(CanonicalBones::RightUpperArm, rua);
    builder.bindCanonicalBone(CanonicalBones::RightLowerArm, rla);
    builder.bindCanonicalBone(CanonicalBones::RightHand, rh);
    builder.bindCanonicalBone(CanonicalBones::LeftUpperLeg, lul);
    builder.bindCanonicalBone(CanonicalBones::LeftLowerLeg, lll);
    builder.bindCanonicalBone(CanonicalBones::LeftFoot, lf);
    builder.bindCanonicalBone(CanonicalBones::RightUpperLeg, rul);
    builder.bindCanonicalBone(CanonicalBones::RightLowerLeg, rll);
    builder.bindCanonicalBone(CanonicalBones::RightFoot, rf);

    MaterialData mat; mat.name = "BodyMat";
    builder.addMaterial(mat);

    // Split body mesh with UV-seam duplicate vertex: source vertex 10 -> split index 0 and 3
    MeshData splitBody;
    splitBody.name = "SplitBody";
    splitBody.sourceTopologyId = "hm08";
    splitBody.sourceTopologyVersion = "1.0";
    splitBody.sourceVertexCount = 13;
    splitBody.sourceVertexIndices = {10, 11, 12, 10};
    splitBody.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,0}};
    splitBody.normals = {{0,0,1}, {0,0,1}, {0,0,1}, {0,0,1}};
    splitBody.indices = {3, 1, 2};
    splitBody.submeshes = {SubmeshRange{0, 3, 0}};
    splitBody.recomputeBoundingBox();
    builder.addMesh(splitBody);

    MeshData cloth;
    cloth.name = "Cloth";
    cloth.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    cloth.normals = {{0,0,1}, {0,0,1}, {0,0,1}};
    cloth.indices = {0, 1, 2};
    cloth.submeshes = {SubmeshRange{0, 3, 0}};
    cloth.recomputeBoundingBox();
    builder.addMesh(cloth);

    const std::string mhcloMatch =
        "basemesh hm08\nverts 0\n10 11 12 0.5 0.5 0.0 0.0 0.0 0.0\n11\n12\n";
    std::string err;
    REQUIRE(builder.addMhcloClothingBinding(mhcloMatch, 1, 0, "split_fit", &err));

    const std::string mhcloMismatch =
        "basemesh other_topo\nverts 0\n10 11 12 0.5 0.5 0.0 0.0 0.0 0.0\n11\n12\n";
    REQUIRE_FALSE(builder.addMhcloClothingBinding(mhcloMismatch, 1, 0, "bad_topo", &err));
    REQUIRE(err.find("mismatches body topology") != std::string::npos);

    const std::string mhcloMissingVert =
        "basemesh hm08\nverts 0\n999\n11\n12\n";
    REQUIRE_FALSE(builder.addMhcloClothingBinding(mhcloMissingVert, 1, 0, "missing_vert", &err));
}


TEST_CASE("MHCLO rejects inconsistent positions for duplicated source vertex IDs", "[clothing][mhclo][topology]") {
    AvatarAsset asset;
    MeshData body;
    body.name = "SplitBody";
    body.sourceTopologyId = "hm08";
    body.sourceTopologyVersion = "1.0";
    body.sourceVertexCount = 13;
    body.sourceVertexIndices = {10, 11, 12, 10};
    // Render vertex 3 claims to be the same source vertex as render vertex 0,
    // but its position differs. Choosing either one would make exact-index fits
    // and interpolated garment skinning depend on arbitrary seam ordering.
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {0.01f,0,0}};
    body.indices = {3, 1, 2};
    asset.meshes.push_back(body);

    MeshData clothing;
    clothing.name = "Garment";
    clothing.positions = {{0,0,0}};
    asset.meshes.push_back(clothing);

    AppearanceEntry entry;
    std::string error;
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(
        "basemesh hm08\nverts 0\n10\n", asset, 1, 0,
        "inconsistent_source_vertex", entry, &error));
    REQUIRE(error.find("source vertex ID 10") != std::string::npos);
    REQUIRE(error.find("inconsistent positions") != std::string::npos);
}

TEST_CASE("MHCLO rejects split source vertices with conflicting skinning weights", "[clothing][mhclo][topology]") {
    AvatarAsset asset;
    MeshData body;
    body.name = "SplitBody";
    body.sourceTopologyId = "hm08";
    body.sourceTopologyVersion = "1.0";
    body.sourceVertexCount = 13;
    body.sourceVertexIndices = {10, 11, 12, 10};
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,0}};
    body.indices = {3, 1, 2};
    asset.meshes.push_back(body);

    MeshData clothing;
    clothing.name = "Garment";
    clothing.positions = {{0,0,0}};
    asset.meshes.push_back(clothing);

    SkinningData bodySkinning;
    bodySkinning.meshIndex = 0;
    const SkinInfluence influences0[] = {{0, 1.0f}};
    const SkinInfluence influences1[] = {{1, 1.0f}};
    const SkinInfluence influences2[] = {{2, 1.0f}};
    const SkinInfluence influences3[] = {{3, 1.0f}};
    bodySkinning.addVertexInfluences(influences0);
    bodySkinning.addVertexInfluences(influences1);
    bodySkinning.addVertexInfluences(influences2);
    bodySkinning.addVertexInfluences(influences3);
    asset.skinning.push_back(bodySkinning);

    AppearanceEntry entry;
    SkinningData clothingSkinning;
    std::string error;
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(
        "basemesh hm08\nverts 0\n10\n", asset, 1, 0,
        "conflicting_source_weights", entry, &error, &clothingSkinning));
    REQUIRE(error.find("source vertex ID 10") != std::string::npos);
    REQUIRE(error.find("inconsistent skinning influences") != std::string::npos);
}

TEST_CASE("MHCLO source-triangle index rejects ambiguous duplicate body triangles", "[clothing][mhclo][topology]") {
    AvatarAsset asset;
    MeshData body;
    body.name = "SplitBody";
    body.sourceTopologyId = "hm08";
    body.sourceTopologyVersion = "1.0";
    body.sourceVertexCount = 13;
    body.sourceVertexIndices = {10, 11, 12, 10};
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,0}};
    body.normals = {{0,0,1}, {0,0,1}, {0,0,1}, {0,0,1}};
    // Two render triangles collapse to the same source-topology triangle.
    body.indices = {3, 1, 2, 0, 1, 2};
    body.submeshes = {SubmeshRange{0, 6, 0}};
    body.recomputeBoundingBox();
    asset.meshes.push_back(body);

    MeshData clothing;
    clothing.name = "Garment";
    clothing.positions = {{0,0,0}, {1,0,0}, {0,1,0}};
    clothing.normals = {{0,0,1}, {0,0,1}, {0,0,1}};
    clothing.indices = {0, 1, 2};
    clothing.submeshes = {SubmeshRange{0, 3, 0}};
    clothing.recomputeBoundingBox();
    asset.meshes.push_back(clothing);

    const std::string mhclo =
        "basemesh hm08\nverts 0\n10 11 12 0.5 0.5 0.0 0.0 0.0 0.0\n";
    AppearanceEntry entry;
    std::string error;
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(
        mhclo, asset, 1, 0, "ambiguous_garment", entry, &error));
    REQUIRE(error.find("unmapped in split topology") != std::string::npos);
}

TEST_CASE("OBJ importer preserves raw source vertex identity across UV seam splits", "[import][obj][topology]") {
    const std::string obj = R"(v 0 0 0
v 1 0 0
v 0 1 0
vt 0 0
vt 1 0
vt 0 1
vt 0.5 0.5
f 1/1 2/2 3/3
f 1/4 3/3 2/2
)";
    ObjImporter importer;
    const auto result = importer.importFromMemory(obj);
    REQUIRE(result.success);
    REQUIRE(result.asset != nullptr);
    REQUIRE(result.asset->meshes.size() == 1);
    const auto& mesh = result.asset->meshes[0];
    REQUIRE(mesh.vertexCount() == 4);
    REQUIRE(mesh.sourceVertexCount == 3);
    REQUIRE((mesh.sourceVertexIndices == std::vector<std::uint32_t>{0, 1, 2, 0}));
}

TEST_CASE("MHCLO expands source-order fit records to every split clothing vertex", "[mhclo][clothing][topology]") {
    AvatarAsset asset;
    asset.identity.avatarUuid = "00000000-0000-4000-8000-0000000000e1";
    asset.identity.schemaVersion = "1.0.0";
    // The imported source topology ID/version is sufficient for MHCLO binding.
    MeshData body;
    body.name = "HM08SplitBody";
    body.sourceTopologyId = "hm08";
    body.sourceTopologyVersion = "1.0";
    body.sourceVertexCount = 13;
    body.sourceVertexIndices = {10, 11, 12, 10};
    body.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,0}};
    body.indices = {3, 1, 2};
    body.submeshes = {SubmeshRange{0,3,0}};
    body.recomputeBoundingBox();

    MeshData clothing;
    clothing.name = "SplitGarment";
    clothing.sourceVertexCount = 3;
    clothing.sourceVertexIndices = {0, 1, 2, 0};
    clothing.positions = {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,0}};
    clothing.indices = {0,1,2, 3,2,1};
    clothing.submeshes = {SubmeshRange{0,6,0}};
    clothing.recomputeBoundingBox();
    asset.meshes = {body, clothing};

    const std::string mhclo = R"(basemesh hm08
verts 0
10 11 12 0.5 0.25 0.25 0 0 0
11
12

)";
    AppearanceEntry entry;
    std::string error;
    REQUIRE(MhcloClothingImporter::buildAppearanceEntry(
        mhclo, asset, 1, 0, "split_garment", entry, &error));
    REQUIRE(entry.clothingFits.size() == 1);
    REQUIRE(entry.clothingFits[0].vertexFits.size() == 4);
    REQUIRE(entry.clothingFits[0].targetSourceTopologyId == "hm08");
    REQUIRE(entry.clothingFits[0].targetSourceTopologyVersion == "1.0");
    REQUIRE(entry.clothingFits[0].vertexFits[0].bodyVertexIndices[0] == 3);
    REQUIRE(entry.clothingFits[0].vertexFits[1].bodyVertexIndices[0] == 1);
    REQUIRE(entry.clothingFits[0].vertexFits[2].bodyVertexIndices[0] == 2);
    REQUIRE(entry.clothingFits[0].vertexFits[3].bodyVertexIndices[0] == 3);
    REQUIRE_THAT(entry.clothingFits[0].vertexFits[0].weights[0],
                 WithinAbs(entry.clothingFits[0].vertexFits[3].weights[0], 1e-6f));

    AvatarAsset noCorrespondence = asset;
    noCorrespondence.meshes[0].sourceVertexIndices.clear();
    REQUIRE_FALSE(MhcloClothingImporter::buildAppearanceEntry(
        mhclo, noCorrespondence, 1, 0, "missing_source_map", entry, &error));
    REQUIRE(error.find("no _UVW_SOURCE_VERTEX_ID correspondence") != std::string::npos);
}

TEST_CASE("GLB importer reads UVW source topology metadata and unsigned source vertex IDs", "[import][glb][topology]") {
    std::vector<std::uint8_t> bin;
    const auto append = [&](const void* data, std::size_t size) {
        const auto* bytes = static_cast<const std::uint8_t*>(data);
        bin.insert(bin.end(), bytes, bytes + size);
    };
    const float positions[9] = {0,0,0, 1,0,0, 0,1,0};
    const std::size_t posOffset = bin.size();
    append(positions, sizeof(positions));
    const std::uint16_t sourceIds[3] = {10, 11, 12};
    const std::size_t sourceOffset = bin.size();
    append(sourceIds, sizeof(sourceIds));
    const std::uint16_t indices[3] = {0, 1, 2};
    const std::size_t indexOffset = bin.size();
    append(indices, sizeof(indices));
    const float morphDeltas[9] = {0,0.1f,0, 0,0.1f,0, 0,0.1f,0};
    const std::size_t morphOffset = bin.size();
    append(morphDeltas, sizeof(morphDeltas));
    while (bin.size() % 4u != 0u) bin.push_back(0u);

    std::string json = R"({
      "asset":{"version":"2.0","extras":{
        "uvwSourceTopology":"hm08",
        "uvwSourceTopologyVersion":"1.0",
        "uvwSourceVertexCount":13
      }},
      "buffers":[{"byteLength":)" + std::to_string(bin.size()) + R"(}],
      "bufferViews":[
        {"buffer":0,"byteOffset":)" + std::to_string(posOffset) + R"(,"byteLength":36},
        {"buffer":0,"byteOffset":)" + std::to_string(sourceOffset) + R"(,"byteLength":6},
        {"buffer":0,"byteOffset":)" + std::to_string(indexOffset) + R"(,"byteLength":6},
        {"buffer":0,"byteOffset":)" + std::to_string(morphOffset) + R"(,"byteLength":36}
      ],
      "accessors":[
        {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
        {"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"},
        {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},
        {"bufferView":3,"componentType":5126,"count":3,"type":"VEC3"}
      ],
      "materials":[{"name":"HeadMat"},{"name":"BodyMat"}],
      "meshes":[{"name":"HM08Body","extras":{
        "targetNames":["body.height"],
        "uvwMorphTargets":[{
          "name":"body.height","morphId":"body.height","category":"Body",
          "defaultWeight":0.25,"minWeight":0.0,"maxWeight":1.5,
          "expressionTags":["height"]}]
      },"primitives":[
        {"attributes":{"POSITION":0,"_UVW_SOURCE_VERTEX_ID":1},
         "indices":2,"material":0,"targets":[{"POSITION":3}]},
        {"attributes":{"POSITION":0,"_UVW_SOURCE_VERTEX_ID":1},
         "indices":2,"material":1,"targets":[{"POSITION":3}]}
      ]}]
    })";
    while (json.size() % 4u != 0u) json.push_back(' ');
    std::vector<std::uint8_t> glb;
    const auto appendU32 = [&](std::uint32_t value) {
        glb.push_back(static_cast<std::uint8_t>(value & 0xffu));
        glb.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
        glb.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xffu));
        glb.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xffu));
    };
    const std::uint32_t totalLength = static_cast<std::uint32_t>(12u + 8u + json.size() + 8u + bin.size());
    appendU32(0x46546C67u);
    appendU32(2u);
    appendU32(totalLength);
    appendU32(static_cast<std::uint32_t>(json.size()));
    appendU32(0x4E4F534Au);
    glb.insert(glb.end(), json.begin(), json.end());
    appendU32(static_cast<std::uint32_t>(bin.size()));
    appendU32(0x004E4942u);
    glb.insert(glb.end(), bin.begin(), bin.end());

    GlbVrmImporter importer;
    const auto result = importer.importFromBytes(glb);
    REQUIRE(result.success);
    REQUIRE(result.asset != nullptr);
    REQUIRE(result.asset->meshes.size() == 2);
    const auto& mesh = result.asset->meshes[0];
    const auto& bodyMaterialMesh = result.asset->meshes[1];
    REQUIRE(mesh.sourceTopologyId == "hm08");
    REQUIRE(mesh.sourceTopologyVersion == "1.0");
    REQUIRE(mesh.sourceVertexCount == 13);
    REQUIRE((mesh.sourceVertexIndices == std::vector<std::uint32_t>{10, 11, 12}));
    REQUIRE(bodyMaterialMesh.sourceTopologyId == "hm08");
    REQUIRE(bodyMaterialMesh.sourceTopologyVersion == "1.0");
    REQUIRE((bodyMaterialMesh.sourceVertexIndices == std::vector<std::uint32_t>{10, 11, 12}));
    REQUIRE(result.asset->morphTargets.size() == 2);
    const auto& importedMorph = result.asset->morphTargets.front();
    REQUIRE(importedMorph.morphId == "body.height");
    REQUIRE(importedMorph.name == "body.height");
    REQUIRE(importedMorph.category == MorphCategory::Body);
    REQUIRE_THAT(importedMorph.defaultWeight, WithinAbs(0.25f, 1e-6f));
    REQUIRE_THAT(importedMorph.minWeight, WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(importedMorph.maxWeight, WithinAbs(1.5f, 1e-6f));
    REQUIRE(importedMorph.expressionTags == std::vector<std::string>{"height"});
    REQUIRE(importedMorph.positionDeltas.size() == 3);
    REQUIRE_THAT(importedMorph.positionDeltas[0].y, WithinAbs(0.1f, 1e-6f));
    REQUIRE(std::get<bool>(importedMorph.extensions.at("uvw.semanticMapping").data));
    const auto& secondPrimitiveMorph = result.asset->morphTargets[1];
    REQUIRE(secondPrimitiveMorph.morphId == importedMorph.morphId);
    REQUIRE(secondPrimitiveMorph.meshIndex == 1);
    const auto importedCapabilities = AvatarRuntimeCapabilities::compute(*result.asset);
    REQUIRE(importedCapabilities.avatar.bodyMorphSliders);
    REQUIRE_FALSE(importedCapabilities.avatar.genericMorphControls);
    AvatarInstance importedInstance = AvatarInstance::create(result.asset);
    REQUIRE(importedInstance.isReady());
    REQUIRE(importedInstance.canShowBodyMorphUI());
    REQUIRE(importedInstance.morphState().morphEntries().size() == 1);
    REQUIRE(importedInstance.morphState().setMorphWeight("body.height", 1.0f));
    MeshMorphDeltaBuffer importedDeltas;
    REQUIRE(importedInstance.evaluateMorphDeltas(0, importedDeltas));
    REQUIRE_THAT(importedDeltas.positionDeltas[0].y, WithinAbs(0.1f, 1e-6f));
    MeshMorphDeltaBuffer secondPrimitiveDeltas;
    REQUIRE(importedInstance.evaluateMorphDeltas(1, secondPrimitiveDeltas));
    REQUIRE_THAT(secondPrimitiveDeltas.positionDeltas[0].y, WithinAbs(0.1f, 1e-6f));
}


TEST_CASE("AvatarAssetBuilder clones an imported asset before appending native resources", "[import][builder][clone]") {
    MockVrmImporter importer;
    const ImportResult imported = importer.importFromMemory("builder_clone");
    REQUIRE(imported.success);
    REQUIRE(imported.asset != nullptr);

    AvatarAssetBuilder builder(*imported.asset);
    const ImportResult cloned = builder.build();
    REQUIRE(cloned.success);
    REQUIRE(cloned.asset != nullptr);
    REQUIRE(cloned.asset->identity.avatarUuid == imported.asset->identity.avatarUuid);
    REQUIRE(cloned.asset->meshes.size() == imported.asset->meshes.size());
    REQUIRE(cloned.asset->materials.size() == imported.asset->materials.size());
    REQUIRE(cloned.asset->deformSkeleton.jointCount() == imported.asset->deformSkeleton.jointCount());
    REQUIRE(cloned.asset->canonicalRig.computeCapabilities().hasCoreComplete ==
            imported.asset->canonicalRig.computeCapabilities().hasCoreComplete);
    REQUIRE(cloned.asset->bindPose.inverseBindMatrices().size() ==
            imported.asset->bindPose.inverseBindMatrices().size());
}

TEST_CASE("MHW import and normalization reject malformed skinning CSR without mutation", "[mhw][clothing][regression]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));

    SkinningData skin;
    skin.meshIndex = 3;
    skin.vertexInfluenceOffsets = {0, 2}; // End offset exceeds the one stored influence.
    skin.influences = {{hips, 1.0f}};
    std::string error;

    REQUIRE_FALSE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"Hips":[[0,0.5]]}})", 1, skeleton, canonical, skin, nullptr, &error));
    REQUIRE(error.find("malformed CSR") != std::string::npos);
    REQUIRE((skin.vertexInfluenceOffsets == std::vector<std::uint32_t>{0, 2}));
    REQUIRE(skin.influences.size() == 1);
    REQUIRE(skin.influences[0].jointIndex == hips);
    REQUIRE_THAT(skin.influences[0].weight, WithinAbs(1.0f, 1e-6f));

    error.clear();
    REQUIRE_FALSE(MhwWeightsImporter::normalizeFinalWeights(1, skin, &error));
    REQUIRE(error.find("malformed CSR") != std::string::npos);
    REQUIRE((skin.vertexInfluenceOffsets == std::vector<std::uint32_t>{0, 2}));
    REQUIRE(skin.influences.size() == 1);
    REQUIRE_THAT(skin.influences[0].weight, WithinAbs(1.0f, 1e-6f));
}

TEST_CASE("MHW overrides expand source vertex weights to UV-split render vertices", "[mhw][clothing][topology]") {
    SkeletonDefinition skeleton;
    const auto hips = skeleton.addJoint("Hips", kInvalidJointIndex, Transform{});
    const auto spine = skeleton.addJoint("Spine", hips, Transform{{0, 0.2f, 0}});
    CanonicalRigBinding canonical;
    REQUIRE(canonical.bind(CanonicalBones::Hips, hips));
    REQUIRE(canonical.bind(CanonicalBones::Spine, spine));

    // 3 source vertices expanded to 4 render vertices where v0 and v3 share sourceId 0.
    const std::vector<std::uint32_t> sourceVertexIndices = {0, 1, 2, 0};
    SkinningData skin;
    skin.meshIndex = 1;
    for (std::size_t i = 0; i < 4; ++i) {
        const SkinInfluence inf[] = {{hips, 1.0f}};
        skin.addVertexInfluences(inf);
    }

    const std::string mhw = R"({"weights":{"Hips":[[0,0.25],[2,1.0]],"Spine":[[0,0.75],[1,0.5]]}})";
    MhwImportStats stats;
    std::string error;
    REQUIRE(MhwWeightsImporter::applyOverrides(
        mhw, 4, skeleton, canonical, skin, &stats, &error, sourceVertexIndices));
    REQUIRE(error.empty());
    // Both render vertex 0 and its UV-seam duplicate render vertex 3 must receive source 0 weights.
    for (const std::size_t rv : {std::size_t{0}, std::size_t{3}}) {
        const auto inf = skin.vertexInfluences(rv);
        REQUIRE(inf.size() == 2);
        REQUIRE(inf[0].jointIndex == hips);
        REQUIRE_THAT(inf[0].weight, WithinAbs(0.25f, 1e-6f));
        REQUIRE(inf[1].jointIndex == spine);
        REQUIRE_THAT(inf[1].weight, WithinAbs(0.75f, 1e-6f));
    }
    // Render vertex 2 (sourceId 2) retains its original Hips weight.
    const auto inf2 = skin.vertexInfluences(2);
    REQUIRE(inf2.size() == 1);
    REQUIRE(inf2[0].jointIndex == hips);
    REQUIRE_THAT(inf2[0].weight, WithinAbs(1.0f, 1e-6f));

    // Without an explicit source domain, an ID beyond the mapped source range is rejected.
    REQUIRE_FALSE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"Spine":[[3,0.5]]}})", 4, skeleton, canonical, skin, nullptr, &error, sourceVertexIndices));

    // OBJ source vertex 3 exists in the raw v table but is not referenced by a face.
    // Its MHW assignment is valid and must be ignored rather than treated as out of range.
    SkinningData unusedSourceSkin;
    for (std::size_t i = 0; i < 4; ++i) {
        const SkinInfluence inf[] = {{hips, 1.0f}};
        unusedSourceSkin.addVertexInfluences(inf);
    }
    REQUIRE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"Spine":[[3,0.5]]}})", 4, skeleton, canonical, unusedSourceSkin,
        nullptr, &error, sourceVertexIndices, 4));
    REQUIRE(error.empty());
    for (std::size_t rv = 0; rv < 4; ++rv) {
        const auto unusedInf = unusedSourceSkin.vertexInfluences(rv);
        REQUIRE(unusedInf.size() == 1);
        REQUIRE(unusedInf[0].jointIndex == hips);
        REQUIRE_THAT(unusedInf[0].weight, WithinAbs(1.0f, 1e-6f));
    }

    // IDs at or beyond the declared raw OBJ source vertex count remain invalid.
    REQUIRE_FALSE(MhwWeightsImporter::applyOverrides(
        R"({"weights":{"Spine":[[4,0.5]]}})", 4, skeleton, canonical, skin,
        nullptr, &error, sourceVertexIndices, 4));
}

TEST_CASE("GlbVrmImporter rejects malformed containers with stable diagnostics", "[import][glb][diagnostics]") {
    GlbVrmImporter importer;

    const std::uint8_t tooSmall[] = {0x00, 0x00, 0x00, 0x00};
    const ImportResult shortResult = importer.importFromBytes(std::span<const std::uint8_t>{tooSmall});
    REQUIRE_FALSE(shortResult.success);
    REQUIRE(shortResult.asset == nullptr);
    REQUIRE(shortResult.diagnostics.size() == 1);
    REQUIRE(shortResult.diagnostics.front().severity == DiagnosticSeverity::Error);
    REQUIRE(shortResult.diagnostics.front().code == "GLB-HDR-01");

    // GLB v2 header followed by a JSON chunk header whose declared payload exceeds totalLength.
    std::vector<std::uint8_t> truncatedChunk(20, 0);
    truncatedChunk[0] = 0x67; truncatedChunk[1] = 0x6C;
    truncatedChunk[2] = 0x54; truncatedChunk[3] = 0x46; // "glTF"
    truncatedChunk[4] = 0x02; // version 2
    truncatedChunk[8] = 20;   // totalLength
    truncatedChunk[12] = 4;   // chunkLength = 4, but no payload remains
    truncatedChunk[16] = 0x4E; truncatedChunk[17] = 0x4F;
    truncatedChunk[18] = 0x53; truncatedChunk[19] = 0x4A; // "JSON"

    const ImportResult chunkResult = importer.importFromBytes(truncatedChunk);
    REQUIRE_FALSE(chunkResult.success);
    REQUIRE(chunkResult.asset == nullptr);
    REQUIRE(chunkResult.diagnostics.size() == 1);
    REQUIRE(chunkResult.diagnostics.front().severity == DiagnosticSeverity::Error);
    REQUIRE(chunkResult.diagnostics.front().code == "GLB-CHUNK-01");
}
