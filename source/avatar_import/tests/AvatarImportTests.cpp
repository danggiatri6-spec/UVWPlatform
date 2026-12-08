#include <algorithm>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <string>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "uvw/asset/AvatarAsset.hpp"
#include "uvw/avatar/CanonicalBoneRegistry.hpp"
#include "uvw/avatar/MathTypes.hpp"
#include "uvw/avatar/PoseBuffer.hpp"
#include "uvw/import/AvatarAssetBuilder.hpp"
#include "uvw/import/GlbVrmImporter.hpp"
#include "uvw/import/MockAvatarImporters.hpp"
#include "uvw/import/ObjImporter.hpp"
#include "uvw/runtime/avatar/AvatarInstance.hpp"
#include "uvw/runtime/avatar/RuntimeMorphState.hpp"
#include "SkinBindingFixture.hpp"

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

    const std::uint8_t joints[12] = {0,1,0,0, 0,0,0,0, 0,0,0,0};
    const std::size_t jntOffset = bin.size();
    appendBytes(joints, sizeof(joints));

    const std::uint16_t weights[12] = {32768,32767,0,0, 65535,0,0,0, 65535,0,0,0};
    const std::size_t wgtOffset = bin.size();
    appendBytes(weights, sizeof(weights));

    const std::uint8_t texCoords[6] = {0,255, 128,64, 255,0};
    const std::size_t uvOffset = bin.size();
    appendBytes(texCoords, sizeof(texCoords));

    const std::size_t bufferByteLength = bin.size();
    while (bin.size() % 4 != 0) bin.push_back(0); // GLB BIN chunk padding is not part of buffer.byteLength.

    std::string json = R"({
      "asset": {"version": "2.0"},
      "extensions": {"VRM": {"exporterVersion": "unit-test"}},
      "buffers": [{"byteLength": )" + std::to_string(bufferByteLength) + R"(}],
      "bufferViews": [
        {"buffer": 0, "byteOffset": )" + std::to_string(posOffset) + R"(, "byteLength": 36},
        {"buffer": 0, "byteOffset": )" + std::to_string(idxOffset) + R"(, "byteLength": 6},
        {"buffer": 0, "byteOffset": )" + std::to_string(jntOffset) + R"(, "byteLength": 12},
        {"buffer": 0, "byteOffset": )" + std::to_string(wgtOffset) + R"(, "byteLength": 24},
        {"buffer": 0, "byteOffset": )" + std::to_string(uvOffset) + R"(, "byteLength": 6}
      ],
      "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"},
        {"bufferView": 1, "componentType": 5123, "count": 3, "type": "SCALAR"},
        {"bufferView": 2, "componentType": 5121, "count": 3, "type": "VEC4"},
        {"bufferView": 3, "componentType": 5123, "normalized": true, "count": 3, "type": "VEC4"},
        {"bufferView": 4, "componentType": 5121, "normalized": true, "count": 3, "type": "VEC2"}
      ],
      "materials": [{"name": "VrmBody", "pbrMetallicRoughness": {"baseColorFactor": [1,1,1,1]}}],
      "meshes": [{"name": "Body", "primitives": [{"attributes": {"POSITION": 0, "JOINTS_0": 2, "WEIGHTS_0": 3, "TEXCOORD_0": 4}, "indices": 1, "material": 0}]}],
      "nodes": [
        {"name": "Hips", "translation": [0, 1, 0], "children": [1, 9, 12]},
        {"name": "Spine", "translation": [0, 0.2, 0], "children": [2, 3, 6]},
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
        {"name": "RightFoot", "translation": [0, -0.45, 0]}
      ],
      "skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}]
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
    REQUIRE(res.success);
    REQUIRE(res.asset != nullptr);
    REQUIRE(res.asset->origin == uvw::asset::AvatarOrigin::ImportedExternal);
    REQUIRE(res.asset->sourceProvenance.sourceFormat == "vrm");
    REQUIRE(res.asset->deformSkeleton.jointCount() == 15);
    REQUIRE(res.asset->skinning.size() == 1);
    REQUIRE(res.asset->meshes[0].texCoords0.size() == 3);
    REQUIRE_THAT(res.asset->meshes[0].texCoords0[0].x, WithinAbs(0.0f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords0[0].y, WithinAbs(1.0f, 1e-6f));
    REQUIRE_THAT(res.asset->meshes[0].texCoords0[1].x, WithinAbs(128.0f / 255.0f, 1e-5f));
    const auto firstVertexWeights = res.asset->skinning[0].vertexInfluences(0);
    REQUIRE(firstVertexWeights.size() == 2);
    REQUIRE_THAT(firstVertexWeights[0].weight, WithinAbs(32768.0f / 65535.0f, 1e-5f));
    REQUIRE_THAT(firstVertexWeights[1].weight, WithinAbs(32767.0f / 65535.0f, 1e-5f));

    // The accessor must fit inside its own bufferView, even when the BIN chunk
    // contains enough trailing bytes to make the absolute read appear in range.
    auto truncatedBufferViewGlb = glb;
    std::string truncatedJson(
        reinterpret_cast<const char*>(truncatedBufferViewGlb.data() + 20), json.size());
    const std::string firstPositionViewLength = "\"byteLength\": 36";
    const auto lengthPos = truncatedJson.find(firstPositionViewLength);
    REQUIRE(lengthPos != std::string::npos);
    truncatedJson.replace(lengthPos + firstPositionViewLength.size() - 2, 2, " 8");
    std::memcpy(truncatedBufferViewGlb.data() + 20, truncatedJson.data(), truncatedJson.size());
    const ImportResult truncatedViewRes = importer.importFromBytes(truncatedBufferViewGlb);
    REQUIRE_FALSE(truncatedViewRes.success);
    REQUIRE(truncatedViewRes.asset == nullptr);

    // A bufferView must explicitly identify its source buffer.
    auto missingBufferReferenceGlb = glb;
    std::string missingBufferJson(
        reinterpret_cast<const char*>(missingBufferReferenceGlb.data() + 20), json.size());
    const auto bufferReferencePos = missingBufferJson.find("\"buffer\": 0");
    REQUIRE(bufferReferencePos != std::string::npos);
    missingBufferJson.replace(bufferReferencePos, 8, "\"bufxxx\": 0");
    std::memcpy(missingBufferReferenceGlb.data() + 20, missingBufferJson.data(), missingBufferJson.size());
    const ImportResult missingBufferReferenceRes = importer.importFromBytes(missingBufferReferenceGlb);
    REQUIRE_FALSE(missingBufferReferenceRes.success);
    REQUIRE(missingBufferReferenceRes.asset == nullptr);

    // Indices must be within the primitive's vertex range.
    auto outOfRangeIndexGlb = glb;
    const std::size_t binChunkDataOffset = 12 + 8 + json.size() + 8;
    outOfRangeIndexGlb[binChunkDataOffset + idxOffset] = 3;
    outOfRangeIndexGlb[binChunkDataOffset + idxOffset + 1] = 0;
    const ImportResult outOfRangeIndexRes = importer.importFromBytes(outOfRangeIndexGlb);
    REQUIRE_FALSE(outOfRangeIndexRes.success);
    REQUIRE(outOfRangeIndexRes.asset == nullptr);

    // Base attributes not represented by MeshData must fail instead of disappearing.
    auto unsupportedBaseAttributeGlb = glb;
    std::string unsupportedAttributeJson(
        reinterpret_cast<const char*>(unsupportedBaseAttributeGlb.data() + 20), json.size());
    const auto unsupportedUvPos = unsupportedAttributeJson.find("\"TEXCOORD_0\"");
    REQUIRE(unsupportedUvPos != std::string::npos);
    unsupportedAttributeJson.replace(unsupportedUvPos, std::string("\"TEXCOORD_0\"").size(), "\"TANGENT   \"");
    std::memcpy(unsupportedBaseAttributeGlb.data() + 20, unsupportedAttributeJson.data(), unsupportedAttributeJson.size());
    const ImportResult unsupportedBaseAttributeRes = importer.importFromBytes(unsupportedBaseAttributeGlb);
    REQUIRE_FALSE(unsupportedBaseAttributeRes.success);
    REQUIRE(unsupportedBaseAttributeRes.asset == nullptr);

    // Additional numbered influence sets are not silently discarded.
    auto unsupportedAdditionalInfluenceGlb = glb;
    std::string additionalInfluenceJson(
        reinterpret_cast<const char*>(unsupportedAdditionalInfluenceGlb.data() + 20), json.size());
    const std::string texCoordAttribute = "\"TEXCOORD_0\"";
    const auto texCoordAttributePos = additionalInfluenceJson.find(texCoordAttribute);
    REQUIRE(texCoordAttributePos != std::string::npos);
    additionalInfluenceJson.replace(texCoordAttributePos, texCoordAttribute.size(), "\"JOINTS_1  \"");
    std::memcpy(unsupportedAdditionalInfluenceGlb.data() + 20, additionalInfluenceJson.data(), additionalInfluenceJson.size());
    const ImportResult unsupportedAdditionalInfluenceRes = importer.importFromBytes(unsupportedAdditionalInfluenceGlb);
    REQUIRE_FALSE(unsupportedAdditionalInfluenceRes.success);
    REQUIRE(unsupportedAdditionalInfluenceRes.asset == nullptr);

    // A positive-weight JOINTS_0 entry must resolve inside the selected skin.
    auto invalidJointIndexGlb = glb;
    invalidJointIndexGlb[binChunkDataOffset + jntOffset] = 255;
    const ImportResult invalidJointIndexRes = importer.importFromBytes(invalidJointIndexGlb);
    REQUIRE_FALSE(invalidJointIndexRes.success);
    REQUIRE(invalidJointIndexRes.asset == nullptr);

    // POSITION is consumed as three floats per vertex. A different component
    // type must be rejected before any typed read can cross element boundaries.
    auto invalidPositionTypeGlb = glb;
    std::string invalidTypeJson(
        reinterpret_cast<const char*>(invalidPositionTypeGlb.data() + 20), json.size());
    const std::string floatComponentType = "\"componentType\": 5126";
    const auto componentTypePos = invalidTypeJson.find(floatComponentType);
    REQUIRE(componentTypePos != std::string::npos);
    invalidTypeJson.replace(componentTypePos + floatComponentType.size() - 4, 4, "5121");
    std::memcpy(invalidPositionTypeGlb.data() + 20, invalidTypeJson.data(), invalidTypeJson.size());
    const ImportResult invalidPositionTypeRes = importer.importFromBytes(invalidPositionTypeGlb);
    REQUIRE_FALSE(invalidPositionTypeRes.success);
    REQUIRE(invalidPositionTypeRes.asset == nullptr);

    auto rebuildGlbWithJson = [&](std::string modifiedJson) {
        while (modifiedJson.size() % 4 != 0) modifiedJson.push_back(' ');
        std::vector<std::uint8_t> rebuilt;
        const std::uint32_t rebuiltLength = 12u + 8u +
            static_cast<std::uint32_t>(modifiedJson.size()) + 8u +
            static_cast<std::uint32_t>(bin.size());
        auto appendU32 = [&](std::uint32_t value) {
            rebuilt.push_back(static_cast<std::uint8_t>(value & 0xFFu));
            rebuilt.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xFFu));
            rebuilt.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xFFu));
            rebuilt.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xFFu));
        };
        appendU32(0x46546C67u);
        appendU32(2u);
        appendU32(rebuiltLength);
        appendU32(static_cast<std::uint32_t>(modifiedJson.size()));
        appendU32(0x4E4F534Au);
        rebuilt.insert(rebuilt.end(), modifiedJson.begin(), modifiedJson.end());
        appendU32(static_cast<std::uint32_t>(bin.size()));
        appendU32(0x004E4942u);
        rebuilt.insert(rebuilt.end(), bin.begin(), bin.end());
        return rebuilt;
    };

    // Unsupported multi-skin assets must fail instead of silently using skins[0].
    std::string multipleSkinsJson = json;
    const std::string singleSkin = R"("skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}])";
    const auto singleSkinPos = multipleSkinsJson.find(singleSkin);
    REQUIRE(singleSkinPos != std::string::npos);
    multipleSkinsJson.replace(singleSkinPos, singleSkin.size(),
        R"("skins": [{"joints": [0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]}, {"joints": [0,1,2]}])");
    const auto multipleSkinsGlb = rebuildGlbWithJson(multipleSkinsJson);
    const ImportResult multipleSkinsRes = importer.importFromBytes(multipleSkinsGlb);
    REQUIRE_FALSE(multipleSkinsRes.success);
    REQUIRE(multipleSkinsRes.asset == nullptr);

    // Duplicate skin joint node indices must be rejected before skeleton construction.
    std::string duplicateJointJson = json;
    const auto jointArrayPos = duplicateJointJson.find(R"("joints": [0,1,2)");
    REQUIRE(jointArrayPos != std::string::npos);
    duplicateJointJson.replace(jointArrayPos, std::string(R"("joints": [0,1,2)").size(),
        R"("joints": [0,0,2)");
    const auto duplicateJointGlb = rebuildGlbWithJson(duplicateJointJson);
    const ImportResult duplicateJointRes = importer.importFromBytes(duplicateJointGlb);
    REQUIRE_FALSE(duplicateJointRes.success);
    REQUIRE(duplicateJointRes.asset == nullptr);

    // Inverse bind matrices must not be silently discarded.
    std::string inverseBindJson = json;
    const auto skinJointsPos = inverseBindJson.find(R"("joints":)");
    REQUIRE(skinJointsPos != std::string::npos);
    inverseBindJson.insert(skinJointsPos, R"("inverseBindMatrices": 0, )");
    const auto inverseBindGlb = rebuildGlbWithJson(inverseBindJson);
    const ImportResult inverseBindRes = importer.importFromBytes(inverseBindGlb);
    REQUIRE_FALSE(inverseBindRes.success);
    REQUIRE(inverseBindRes.asset == nullptr);

    // A node-level skin selection is valid glTF but cannot yet be represented.
    std::string nodeSkinJson = json;
    const auto hipsNamePos = nodeSkinJson.find(R"("name": "Hips")");
    REQUIRE(hipsNamePos != std::string::npos);
    nodeSkinJson.insert(hipsNamePos + std::string(R"("name": "Hips")").size(), R"(, "skin": 0)");
    const auto nodeSkinGlb = rebuildGlbWithJson(nodeSkinJson);
    const ImportResult nodeSkinRes = importer.importFromBytes(nodeSkinGlb);
    REQUIRE_FALSE(nodeSkinRes.success);
    REQUIRE(nodeSkinRes.asset == nullptr);

    // A non-joint intermediary parent must not be dropped from the joint hierarchy.
    std::string intermediaryJson = json;
    const std::string lastJointNode = R"({"name": "RightFoot", "translation": [0, -0.45, 0]})";
    const auto lastJointPos = intermediaryJson.find(lastJointNode);
    REQUIRE(lastJointPos != std::string::npos);
    intermediaryJson.replace(lastJointPos, lastJointNode.size(),
        lastJointNode + R"(, {"name": "HelperNode", "children": [0]})");
    const auto intermediaryNodeGlb = rebuildGlbWithJson(intermediaryJson);
    const ImportResult intermediaryNodeRes = importer.importFromBytes(intermediaryNodeGlb);
    REQUIRE_FALSE(intermediaryNodeRes.success);
    REQUIRE(intermediaryNodeRes.asset == nullptr);

    AvatarInstance inst = AvatarInstance::create(res.asset);
    REQUIRE(inst.isReady());
    REQUIRE(inst.canUseAnimation());
    REQUIRE_FALSE(inst.canShowBodyMorphUI());
}


TEST_CASE("GlbVrmImporter imports primitive morph target deltas and default weights", "[import][glb][morph]") {
    std::vector<std::uint8_t> bin;
    auto appendBytes = [&](const void* data, std::size_t size) {
        const auto* bytes = static_cast<const std::uint8_t*>(data);
        bin.insert(bin.end(), bytes, bytes + size);
    };
    const float positions[9] = {0,0,0, 1,0,0, 0,1,0};
    const std::size_t posOffset = bin.size();
    appendBytes(positions, sizeof(positions));
    const float deltas[9] = {0,0,0.25f, 0,0,0.5f, 0,0,0.75f};
    const std::size_t deltaOffset = bin.size();
    appendBytes(deltas, sizeof(deltas));
    const std::uint16_t indices[3] = {0,1,2};
    const std::size_t indexOffset = bin.size();
    appendBytes(indices, sizeof(indices));
    while (bin.size() % 4 != 0) bin.push_back(0);

    std::string json = R"({
      "asset":{"version":"2.0"},
      "buffers":[{"byteLength":)" + std::to_string(bin.size()) + R"(}],
      "bufferViews":[
        {"buffer":0,"byteOffset":)" + std::to_string(posOffset) + R"(,"byteLength":36},
        {"buffer":0,"byteOffset":)" + std::to_string(deltaOffset) + R"(,"byteLength":36},
        {"buffer":0,"byteOffset":)" + std::to_string(indexOffset) + R"(,"byteLength":6}
      ],
      "accessors":[
        {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},
        {"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
        {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"}
      ],
      "meshes":[{
        "name":"MorphBody",
        "weights":[1.75],
        "extras":{"targetNames":["body.raise"]},
        "primitives":[{
          "attributes":{"POSITION":0},
          "indices":2,
          "targets":[{"POSITION":1}]
        }]
      }]
    })";
    while (json.size() % 4 != 0) json.push_back(' ');
    const std::uint32_t totalLength = 12u + 8u + static_cast<std::uint32_t>(json.size()) +
        8u + static_cast<std::uint32_t>(bin.size());
    std::vector<std::uint8_t> glb;
    auto pushU32 = [&](std::uint32_t value) {
        glb.push_back(static_cast<std::uint8_t>(value & 0xffu));
        glb.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
        glb.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xffu));
        glb.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xffu));
    };
    pushU32(0x46546c67u);
    pushU32(2u);
    pushU32(totalLength);
    pushU32(static_cast<std::uint32_t>(json.size()));
    pushU32(0x4e4f534au);
    glb.insert(glb.end(), json.begin(), json.end());
    pushU32(static_cast<std::uint32_t>(bin.size()));
    pushU32(0x004e4942u);
    glb.insert(glb.end(), bin.begin(), bin.end());

    GlbVrmImporter importer(AvatarSourceFormat::GltfBinary);
    const ImportResult result = importer.importFromBytes(glb);
    REQUIRE(result.success);
    REQUIRE(result.asset != nullptr);
    REQUIRE(result.asset->meshes.size() == 1);
    REQUIRE(result.asset->morphTargets.size() == 1);
    const auto& morph = result.asset->morphTargets.front();
    REQUIRE(morph.morphId == "gltf.mesh0.target0");
    REQUIRE(morph.name == "body.raise");
    REQUIRE(morph.meshIndex == 0);
    REQUIRE(morph.category == uvw::asset::MorphCategory::Custom);
    REQUIRE_THAT(morph.defaultWeight, WithinAbs(1.75f, 1e-6f));
    REQUIRE(morph.minWeight < 0.0f);
    REQUIRE(morph.maxWeight > 1.75f);
    RuntimeMorphState instanceMorphState;
    instanceMorphState.initialize(*result.asset);
    REQUIRE_THAT(instanceMorphState.morphWeight(morph.morphId).value_or(0.0f), WithinAbs(1.75f, 1e-6f));
    REQUIRE(morph.positionDeltas.size() == 3);
    REQUIRE_THAT(morph.positionDeltas[0].z, WithinAbs(0.25f, 1e-6f));
    REQUIRE_THAT(morph.positionDeltas[1].z, WithinAbs(0.5f, 1e-6f));
    REQUIRE_THAT(morph.positionDeltas[2].z, WithinAbs(0.75f, 1e-6f));
}


TEST_CASE("GlbVrmImporter decodes JSON Unicode escapes and rejects duplicate object keys", "[import][glb][json]") {
    auto makeGlb = [](std::string json) {
        std::vector<std::uint8_t> bin;
        const float positions[9] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
        const auto* positionBytes = reinterpret_cast<const std::uint8_t*>(positions);
        bin.insert(bin.end(), positionBytes, positionBytes + sizeof(positions));
        while (bin.size() % 4 != 0) bin.push_back(0);
        while (json.size() % 4 != 0) json.push_back(' ');

        const std::uint32_t totalLength = 12u + 8u + static_cast<std::uint32_t>(json.size()) +
            8u + static_cast<std::uint32_t>(bin.size());
        std::vector<std::uint8_t> glb;
        auto pushU32 = [&](std::uint32_t value) {
            glb.push_back(static_cast<std::uint8_t>(value & 0xffu));
            glb.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
            glb.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xffu));
            glb.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xffu));
        };
        pushU32(0x46546c67u);
        pushU32(2u);
        pushU32(totalLength);
        pushU32(static_cast<std::uint32_t>(json.size()));
        pushU32(0x4e4f534au);
        glb.insert(glb.end(), json.begin(), json.end());
        pushU32(static_cast<std::uint32_t>(bin.size()));
        pushU32(0x004e4942u);
        glb.insert(glb.end(), bin.begin(), bin.end());
        return glb;
    };

    const std::string validJson = R"({
      "asset":{"version":"2.0"},
      "buffers":[{"byteLength":36}],
      "bufferViews":[{"buffer":0,"byteLength":36}],
      "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],
      "materials":[{"name":"Caf\u00e9-\uD83D\uDE00"}],
      "meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]
    })";
    GlbVrmImporter importer(AvatarSourceFormat::GltfBinary);
    const auto valid = importer.importFromBytes(makeGlb(validJson));
    REQUIRE(valid.success);
    REQUIRE(valid.asset != nullptr);
    REQUIRE(valid.asset->materials.size() == 1);
    REQUIRE(valid.asset->materials[0].name == std::string("Caf\xC3\xA9-\xF0\x9F\x98\x80"));

    // Valid raw UTF-8 bytes are preserved, while malformed sequences are rejected.
    std::string rawUtf8Json = validJson;
    const std::string encodedName = R"("Caf\u00e9-\uD83D\uDE00")";
    const auto namePos = rawUtf8Json.find(encodedName);
    REQUIRE(namePos != std::string::npos);
    const std::string rawUtf8Name = std::string("\"Caf") + "\xC3\xA9-\xF0\x9F\x98\x80" + "\"";
    rawUtf8Json.replace(namePos, encodedName.size(), rawUtf8Name);
    const auto rawUtf8 = importer.importFromBytes(makeGlb(rawUtf8Json));
    REQUIRE(rawUtf8.success);
    REQUIRE(rawUtf8.asset->materials[0].name == std::string("Caf\xC3\xA9-\xF0\x9F\x98\x80"));

    for (const std::string invalidSequence : {
             std::string(1, static_cast<char>(0xFF)),
             std::string(1, static_cast<char>(0x80)),
             std::string("\xC0\xAF", 2),
             std::string("\xED\xA0\x80", 3),
             std::string("\xF4\x90\x80\x80", 4),
             std::string("\xC3(", 2)}) {
        std::string invalidUtf8Json = validJson;
        const auto invalidNamePos = invalidUtf8Json.find(encodedName);
        REQUIRE(invalidNamePos != std::string::npos);
        std::string invalidName = "\"Bad";
        invalidName += invalidSequence;
        invalidName += '"';
        invalidUtf8Json.replace(invalidNamePos, encodedName.size(), invalidName);
        const auto invalidUtf8 = importer.importFromBytes(makeGlb(invalidUtf8Json));
        REQUIRE_FALSE(invalidUtf8.success);
        REQUIRE(invalidUtf8.asset == nullptr);
    }

    const std::string duplicateKeyJson = R"({
      "asset":{"version":"2.0"},
      "asset":{"version":"2.0"},
      "buffers":[{"byteLength":36}],
      "bufferViews":[{"buffer":0,"byteLength":36}],
      "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],
      "meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]
    })";
    const auto duplicate = importer.importFromBytes(makeGlb(duplicateKeyJson));
    REQUIRE_FALSE(duplicate.success);
    REQUIRE(duplicate.asset == nullptr);

    // JSON numeric syntax must not inherit strtod extensions such as leading
    // plus signs, leading zeroes, or a missing integer/fraction digit.
    const std::string numericJsonTemplate = R"({
      "asset":{"version":"2.0"},
      "buffers":[{"byteLength":36}],
      "bufferViews":[{"buffer":0,"byteLength":36}],
      "accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],
      "meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}]
    })";
    for (const std::string invalidNumber : {"+36", "036", ".36", "36.", "1e", "1e+"}) {
        std::string invalidJson = numericJsonTemplate;
        const auto numberPos = invalidJson.find("36");
        REQUIRE(numberPos != std::string::npos);
        invalidJson.replace(numberPos, 2, invalidNumber);
        const auto invalid = importer.importFromBytes(makeGlb(invalidJson));
        REQUIRE_FALSE(invalid.success);
        REQUIRE(invalid.asset == nullptr);
    }

    // Exponent notation is valid JSON and must remain accepted.
    std::string exponentJson = numericJsonTemplate;
    const auto exponentPos = exponentJson.find("36");
    REQUIRE(exponentPos != std::string::npos);
    exponentJson.replace(exponentPos, 2, "3.6e1");
    const auto exponent = importer.importFromBytes(makeGlb(exponentJson));
    REQUIRE(exponent.success);
    REQUIRE(exponent.asset != nullptr);

    // Only the four JSON whitespace characters are accepted.
    for (const char invalidWhitespace : {'\v', '\f'}) {
        std::string invalidWhitespaceJson = validJson;
        const auto whitespacePos = invalidWhitespaceJson.find('\n');
        REQUIRE(whitespacePos != std::string::npos);
        invalidWhitespaceJson.replace(whitespacePos, 1, 1, invalidWhitespace);
        const auto invalidWhitespaceResult = importer.importFromBytes(makeGlb(invalidWhitespaceJson));
        REQUIRE_FALSE(invalidWhitespaceResult.success);
        REQUIRE(invalidWhitespaceResult.asset == nullptr);
    }

    // All four permitted JSON whitespace characters remain valid.
    std::string permittedWhitespaceJson = validJson;
    const auto permittedPos = permittedWhitespaceJson.find('\n');
    REQUIRE(permittedPos != std::string::npos);
    permittedWhitespaceJson.replace(permittedPos, 1, " \t\r\n");
    const auto permittedWhitespace = importer.importFromBytes(makeGlb(permittedWhitespaceJson));
    REQUIRE(permittedWhitespace.success);
    REQUIRE(permittedWhitespace.asset != nullptr);
}

TEST_CASE("SkinBinding fixture serializes source-order IBM and CPU oracle preserves world-space output",
          "[skinbinding][fixture][oracle]") {
    using namespace uvw::import::test;

    const SkinBindingFixture fixture = buildSkinBindingFixture();
    REQUIRE(validateSerializedAccessorMetadata(fixture));

    // The metadata guard must reject a JSON accessor layout that no longer
    // points at the serialized BIN bytes used by the oracle.
    SkinBindingFixture corruptedMetadata = fixture;
    const std::string validJointOffset =
        "\"byteOffset\":" + std::to_string(fixture.jointsOffset);
    const std::string invalidJointOffset =
        "\"byteOffset\":" + std::to_string(fixture.jointsOffset + 1u);
    const auto jsonBegin = corruptedMetadata.glb.begin() + 20;
    const auto jsonEnd = jsonBegin + static_cast<std::ptrdiff_t>(fixture.jsonChunkLength);
    const auto jointOffsetIt = std::search(
        jsonBegin, jsonEnd, validJointOffset.begin(), validJointOffset.end());
    REQUIRE(jointOffsetIt != jsonEnd);
    std::copy(invalidJointOffset.begin(), invalidJointOffset.end(), jointOffsetIt);
    REQUIRE_FALSE(validateSerializedAccessorMetadata(corruptedMetadata));

    // The declared glTF buffer.byteLength must exclude only legal BIN padding
    // and must still match the actual serialized buffer payload.
    SkinBindingFixture corruptedBufferLength = fixture;
    const std::string validBufferLength =
        "\"buffers\":[{\"byteLength\":" + std::to_string(fixture.bufferByteLength);
    const std::string invalidBufferLength =
        "\"buffers\":[{\"byteLength\":" + std::to_string(fixture.bufferByteLength + 1u);
    const auto bufferLengthIt = std::search(
        corruptedBufferLength.glb.begin() + 20,
        corruptedBufferLength.glb.begin() + 20 +
            static_cast<std::ptrdiff_t>(fixture.jsonChunkLength),
        validBufferLength.begin(), validBufferLength.end());
    REQUIRE(bufferLengthIt != corruptedBufferLength.glb.begin() + 20 +
        static_cast<std::ptrdiff_t>(fixture.jsonChunkLength));
    std::copy(invalidBufferLength.begin(), invalidBufferLength.end(), bufferLengthIt);
    REQUIRE_FALSE(validateSerializedAccessorMetadata(corruptedBufferLength));

    REQUIRE(fixture.glb.size() > fixture.binChunkDataOffset);
    REQUIRE(fixture.glb[0] == 0x67);
    REQUIRE(fixture.glb[1] == 0x6c);
    REQUIRE(fixture.glb[2] == 0x54);
    REQUIRE(fixture.glb[3] == 0x46);
    REQUIRE(fixture.glb[4] == 2);
    REQUIRE(readU32LE(fixture.glb, 8) == fixture.glb.size());
    REQUIRE(readU32LE(fixture.glb, fixture.binChunkDataOffset - 4) == 0x004e4942u);
    REQUIRE(fixture.glb.size() == fixture.binChunkDataOffset +
        static_cast<std::size_t>(fixture.glb[fixture.binChunkDataOffset - 8]) +
        (static_cast<std::size_t>(fixture.glb[fixture.binChunkDataOffset - 7]) << 8u) +
        (static_cast<std::size_t>(fixture.glb[fixture.binChunkDataOffset - 6]) << 16u) +
        (static_cast<std::size_t>(fixture.glb[fixture.binChunkDataOffset - 5]) << 24u));

    // Source skin order [node 3, node 1] intentionally differs from the
    // internal deform-skeleton order [node 1, node 3].
    REQUIRE(fixture.skinJointSourceNodes[0] == 3);
    REQUIRE(fixture.skinJointSourceNodes[1] == 1);
    REQUIRE(fixture.sourceOrdinalToInternalJoint[0] == 1);
    REQUIRE(fixture.sourceOrdinalToInternalJoint[1] == 0);

    // Independently reconstruct the source scene graph for the CPU oracle.
    // These matrix builders intentionally do not call the fixture builder's trs()
    // or reuse its precomputed global matrices.
    const auto translation = [](double x, double y, double z) {
        glm::dmat4 m(1.0);
        m[3] = glm::dvec4(x, y, z, 1.0);
        return m;
    };
    const auto scaling = [](double x, double y, double z) {
        glm::dmat4 m(1.0);
        m[0][0] = x;
        m[1][1] = y;
        m[2][2] = z;
        return m;
    };
    const auto rotationZ = [](double radians) {
        glm::dmat4 m(1.0);
        const double c = std::cos(radians);
        const double s = std::sin(radians);
        m[0][0] = c;  m[1][0] = -s;
        m[0][1] = s;  m[1][1] = c;
        return m;
    };
    const auto rotationY = [](double radians) {
        glm::dmat4 m(1.0);
        const double c = std::cos(radians);
        const double s = std::sin(radians);
        m[0][0] = c;  m[2][0] = s;
        m[0][2] = -s; m[2][2] = c;
        return m;
    };

    const glm::dmat4 oracleJointRoot = translation(1.0, 0.0, 0.0);
    const glm::dmat4 oracleHelper =
        translation(0.0, 1.0, 0.0) * rotationZ(glm::radians(30.0)) * scaling(1.0, 2.0, 1.0);
    const glm::dmat4 oracleJointTip = translation(0.0, 0.0, 1.0);
    const glm::dmat4 oracleJointTipGlobal = oracleJointRoot * oracleHelper * oracleJointTip;
    // Internal skeleton order is [node 1, node 3], while glTF Skin order is [node 3, node 1].
    const std::array<glm::dmat4, 2> oracleInternalJointGlobals = {
        oracleJointRoot,
        oracleJointTipGlobal
    };
    const std::array<glm::dmat4, 2> oracleSourceJointGlobals = {
        oracleJointTipGlobal,
        oracleJointRoot
    };
    const glm::dmat4 oracleMeshReference =
        translation(2.0, 0.0, 0.0) * rotationY(glm::radians(90.0)) * scaling(2.0, 1.0, 0.5);
    const glm::dmat4 oracleMeshReuse =
        translation(-3.0, 0.0, 1.0) * rotationZ(glm::radians(20.0)) * scaling(1.0, 1.5, 1.0);

    const auto expectMatrixNear = [](const glm::dmat4& actual,
                                     const glm::dmat4& expected,
                                     double epsilon = 2e-5) {
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) {
                REQUIRE(std::abs(actual[column][row] - expected[column][row]) <= epsilon);
            }
        }
    };
    const auto expectPositionNear = [](const glm::dvec3& actual,
                                       const glm::dvec3& expected,
                                       double epsilon = 3e-5) {
        REQUIRE(std::abs(actual.x - expected.x) <= epsilon);
        REQUIRE(std::abs(actual.y - expected.y) <= epsilon);
        REQUIRE(std::abs(actual.z - expected.z) <= epsilon);
    };

    // The matrices are read back from the serialized GLB BIN chunk rather
    // than reused from the fixture builder's in-memory values.
    for (std::size_t sourceOrdinal = 0; sourceOrdinal < 2; ++sourceOrdinal) {
        const glm::dmat4 decoded = readSerializedInverseBindMatrix(fixture, sourceOrdinal);
        const glm::dmat4 expected =
            glm::inverse(oracleSourceJointGlobals[sourceOrdinal]) * oracleMeshReference;
        expectMatrixNear(decoded, expected);
    }

    double maximumWorldSpaceError = 0.0;
    double sumSquaredWorldSpaceError = 0.0;
    std::size_t worldSpaceComparisonCount = 0;

    for (std::size_t vertex = 0; vertex < fixture.positions.size(); ++vertex) {
        // Decode POSITION, JOINTS_0, and WEIGHTS_0 from the actual GLB BIN
        // chunk. Convert influence slots to Skin source-joint ordinal weights.
        const glm::dvec3 serializedPosition = readSerializedPosition(fixture, vertex);
        const auto serializedJoints = readSerializedJointIndices(fixture, vertex);
        const auto serializedWeights = readSerializedWeights(fixture, vertex);
        std::array<double, 2> sourceOrdinalWeights{0.0, 0.0};
        double totalWeight = 0.0;
        for (std::size_t influence = 0; influence < 4; ++influence) {
            if (serializedWeights[influence] <= 0.0) continue;
            REQUIRE(serializedJoints[influence] < 2);
            sourceOrdinalWeights[serializedJoints[influence]] += serializedWeights[influence];
            totalWeight += serializedWeights[influence];
        }
        REQUIRE(std::abs(totalWeight - 1.0) <= 1e-6);

        const glm::dvec3 worldOracle =
            evaluateWorldSpaceLbs(fixture, oracleInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                                  serializedPosition, sourceOrdinalWeights);

        // Reference-node bind pose: each joint palette collapses to the
        // reference Mesh Node global transform.
        expectPositionNear(worldOracle,
            glm::dvec3(oracleMeshReference * glm::dvec4(serializedPosition, 1.0)));

        // Mesh-local palette followed by the Mesh Node transform must produce
        // the same world result for both nodes sharing the Skin.
        const glm::dvec3 referenceNodeResult =
            evaluateMeshLocalThenWorldLbs(fixture, oracleInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                                           oracleMeshReference, serializedPosition, sourceOrdinalWeights);
        const glm::dvec3 reusedNodeResult =
            evaluateMeshLocalThenWorldLbs(fixture, oracleInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                                           oracleMeshReuse, serializedPosition, sourceOrdinalWeights);
        expectPositionNear(referenceNodeResult, worldOracle);
        expectPositionNear(reusedNodeResult, worldOracle);
        const double referenceError = glm::length(referenceNodeResult - worldOracle);
        const double reuseError = glm::length(reusedNodeResult - worldOracle);
        maximumWorldSpaceError = std::max({maximumWorldSpaceError, referenceError, reuseError});
        sumSquaredWorldSpaceError += referenceError * referenceError + reuseError * reuseError;
        worldSpaceComparisonCount += 2;
    }
    const double rmsWorldSpaceError =
        std::sqrt(sumSquaredWorldSpaceError / static_cast<double>(worldSpaceComparisonCount));
    INFO("SkinBinding world-space comparison max error = " << maximumWorldSpaceError
         << ", RMS error = " << rmsWorldSpaceError);
    REQUIRE(maximumWorldSpaceError <= 3e-5);
    REQUIRE(rmsWorldSpaceError <= 2e-5);

    // The ordinary HelperTransform is part of node 3's global transform.
    const glm::dmat4 withoutHelper = oracleJointRoot * oracleJointTip;
    REQUIRE(std::abs(oracleJointTipGlobal[3][1] - withoutHelper[3][1]) > 0.1);

    // A changed JointTip local rotation must deform vertices with a non-zero
    // influence on source Skin joint ordinal 0 (node 3), while both shared
    // Mesh Nodes still produce identical final world-space positions.
    const glm::dmat4 posedJointTipLocal =
        translation(0.0, 0.0, 1.0) * rotationZ(glm::radians(35.0));
    const glm::dmat4 posedJointTipGlobal = oracleJointRoot * oracleHelper * posedJointTipLocal;
    const std::array<glm::dmat4, 2> posedInternalJointGlobals = {
        oracleJointRoot,
        posedJointTipGlobal
    };
    bool observedPoseDeformation = false;
    for (std::size_t vertex = 0; vertex < fixture.positions.size(); ++vertex) {
        const glm::dvec3 position = readSerializedPosition(fixture, vertex);
        const auto joints = readSerializedJointIndices(fixture, vertex);
        const auto weights = readSerializedWeights(fixture, vertex);
        std::array<double, 2> sourceWeights{0.0, 0.0};
        for (std::size_t influence = 0; influence < 4; ++influence) {
            if (weights[influence] > 0.0) {
                REQUIRE(joints[influence] < 2);
                sourceWeights[joints[influence]] += weights[influence];
            }
        }

        const glm::dvec3 bindResult =
            evaluateWorldSpaceLbs(fixture, oracleInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                                  position, sourceWeights);
        const glm::dvec3 posedResult =
            evaluateWorldSpaceLbs(fixture, posedInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                                  position, sourceWeights);
        const glm::dvec3 posedReuse =
            evaluateMeshLocalThenWorldLbs(fixture, posedInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                                          oracleMeshReuse, position, sourceWeights);
        expectPositionNear(posedReuse, posedResult);
        if (sourceWeights[0] > 0.0 &&
            glm::length(posedResult - bindResult) > 1e-4) {
            observedPoseDeformation = true;
        }
    }
    REQUIRE(observedPoseDeformation);

    // Deliberately swap the source-ordinal mapping. The oracle must detect
    // that this maps the source joint slots to the wrong internal joints.
    const std::array<std::uint32_t, 2> wrongJointMapping = {0, 1};
    const glm::dvec3 correctlyMapped =
        evaluateWorldSpaceLbs(fixture, posedInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                              readSerializedPosition(fixture, 0),
                              {0.25, 0.75});
    const glm::dvec3 wronglyMapped =
        evaluateWorldSpaceLbs(fixture, posedInternalJointGlobals, wrongJointMapping,
                              readSerializedPosition(fixture, 0),
                              {0.25, 0.75});
    REQUIRE(glm::length(correctlyMapped - wronglyMapped) > 1e-3);

    // Corrupt one serialized IBM translation component. Since the oracle
    // reads the BIN bytes, the result must change rather than silently using
    // builder-side matrices.
    SkinBindingFixture corruptedIbm = fixture;
    const std::size_t ibmTranslationX =
        corruptedIbm.binChunkDataOffset + corruptedIbm.inverseBindMatricesOffset +
        12u * sizeof(float);
    const float corruptedTranslation = static_cast<float>(
        readFloatLE(corruptedIbm.glb, ibmTranslationX) + 0.5f);
    const std::uint32_t corruptedBits = std::bit_cast<std::uint32_t>(corruptedTranslation);
    corruptedIbm.glb[ibmTranslationX + 0] = static_cast<std::uint8_t>(corruptedBits & 0xffu);
    corruptedIbm.glb[ibmTranslationX + 1] = static_cast<std::uint8_t>((corruptedBits >> 8u) & 0xffu);
    corruptedIbm.glb[ibmTranslationX + 2] = static_cast<std::uint8_t>((corruptedBits >> 16u) & 0xffu);
    corruptedIbm.glb[ibmTranslationX + 3] = static_cast<std::uint8_t>((corruptedBits >> 24u) & 0xffu);
    const glm::dvec3 corruptedResult =
        evaluateWorldSpaceLbs(corruptedIbm, oracleInternalJointGlobals, fixture.sourceOrdinalToInternalJoint,
                              readSerializedPosition(fixture, 0), {0.25, 0.75});
    REQUIRE(glm::length(correctlyMapped - corruptedResult) > 1e-3);
}