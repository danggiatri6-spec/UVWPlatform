#include "uvw/import/MockAvatarImporters.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include "uvw/import/AvatarAssetBuilder.hpp"

namespace uvw::import {

namespace {

using namespace uvw::avatar;
using namespace uvw::asset;

glm::vec3 transformVec3(const glm::mat3& basis, const glm::vec3& v) noexcept {
    return basis * v;
}

void populateCanonicalMeshAndMaterial(
    AvatarAssetBuilder& builder,
    JointIndex hipsIdx,
    const std::string& meshName) {
    MaterialData mat;
    mat.name = "MockSkinPBR";
    builder.addMaterial(mat);

    MeshData mesh;
    mesh.name = meshName;
    mesh.positions = {{0.0f, 0.0f, 0.0f}, {0.2f, 0.0f, 0.0f}, {0.0f, 0.2f, 0.0f}};
    mesh.normals = {{0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f}};
    mesh.texCoords0 = {{0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f}};
    mesh.indices = {0, 1, 2};
    mesh.submeshes = {SubmeshRange{0, 3, 0}};
    builder.addMesh(std::move(mesh));

    SkinningData skin;
    skin.meshIndex = 0;
    for (int v = 0; v < 3; ++v) {
        const SkinInfluence inf[1] = {{hipsIdx, 1.0f}};
        skin.addVertexInfluences(inf);
    }
    builder.addSkinning(std::move(skin));
}

void addSkeletonWithBasis(
    AvatarAssetBuilder& builder,
    const glm::mat3& basisToUvw,
    bool includeNeck,
    const char* namePrefix) {
    // Source coordinates authored in source basis, then converted to UVW (+Y up, +Z forward, +X left).
    // Canonical target offsets in UVW:
    // Hips(0,1,0), Spine(0,0.2,0), [Neck(0,0.2,0)], Head(0,0.2,0), L/R Arms (+/-0.2,0.3,0) -> (+/-0.3,0,0) -> (+/-0.25,0,0)
    const glm::mat3 invBasis = glm::transpose(basisToUvw); // orthogonal rigid rotation
    auto fromUvw = [&](const glm::vec3& uvwPos) {
        return transformVec3(basisToUvw, transformVec3(invBasis, uvwPos));
    };

    const JointIndex hips = builder.addJoint(std::string(namePrefix) + "Hips", kInvalidJointIndex, Transform{fromUvw({0.0f, 1.0f, 0.0f})});
    const JointIndex spine = builder.addJoint(std::string(namePrefix) + "Spine", hips, Transform{fromUvw({0.0f, 0.2f, 0.0f})});

    JointIndex headParent = spine;
    if (includeNeck) {
        const JointIndex neck = builder.addJoint(std::string(namePrefix) + "Neck", spine, Transform{fromUvw({0.0f, 0.2f, 0.0f})});
        builder.bindCanonicalBone(CanonicalBones::Neck, neck);
        headParent = neck;
    }

    const JointIndex head = builder.addJoint(std::string(namePrefix) + "Head", headParent, Transform{fromUvw({0.0f, 0.2f, 0.0f})});
    const JointIndex lua = builder.addJoint(std::string(namePrefix) + "LeftUpperArm", spine, Transform{fromUvw({0.2f, 0.3f, 0.0f})});
    const JointIndex lla = builder.addJoint(std::string(namePrefix) + "LeftLowerArm", lua, Transform{fromUvw({0.3f, 0.0f, 0.0f})});
    const JointIndex lh = builder.addJoint(std::string(namePrefix) + "LeftHand", lla, Transform{fromUvw({0.25f, 0.0f, 0.0f})});
    const JointIndex rua = builder.addJoint(std::string(namePrefix) + "RightUpperArm", spine, Transform{fromUvw({-0.2f, 0.3f, 0.0f})});
    const JointIndex rla = builder.addJoint(std::string(namePrefix) + "RightLowerArm", rua, Transform{fromUvw({-0.3f, 0.0f, 0.0f})});
    const JointIndex rh = builder.addJoint(std::string(namePrefix) + "RightHand", rla, Transform{fromUvw({-0.25f, 0.0f, 0.0f})});
    const JointIndex lul = builder.addJoint(std::string(namePrefix) + "LeftUpperLeg", hips, Transform{fromUvw({0.1f, -0.05f, 0.0f})});
    const JointIndex lll = builder.addJoint(std::string(namePrefix) + "LeftLowerLeg", lul, Transform{fromUvw({0.0f, -0.45f, 0.0f})});
    const JointIndex lf = builder.addJoint(std::string(namePrefix) + "LeftFoot", lll, Transform{fromUvw({0.0f, -0.45f, 0.0f})});
    const JointIndex rul = builder.addJoint(std::string(namePrefix) + "RightUpperLeg", hips, Transform{fromUvw({-0.1f, -0.05f, 0.0f})});
    const JointIndex rll = builder.addJoint(std::string(namePrefix) + "RightLowerLeg", rul, Transform{fromUvw({0.0f, -0.45f, 0.0f})});
    const JointIndex rf = builder.addJoint(std::string(namePrefix) + "RightFoot", rll, Transform{fromUvw({0.0f, -0.45f, 0.0f})});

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

    populateCanonicalMeshAndMaterial(builder, hips, "MockBody");
}

} // namespace

ImportResult MockVrmImporter::importFromMemory(std::string_view label) const {
    AvatarAssetBuilder builder;
    builder.setIdentity(AssetIdentity{"00000000-0000-4000-8000-000000000101", "1.0.0"});
    builder.setMetadata(AssetMetadata{label.empty() ? "MockVRM_Avatar" : std::string(label), "UVW Mock", "", {"mock", "vrm"}});
    builder.setSourceProvenance(SourceProvenance{"vrm0", "0.x-mock", {}});

    // VRM 0.x (-Z forward) -> UVW (+Z forward): R_y(pi) = diag(-1, 1, -1)
    const glm::mat3 cVrm0{
        {-1.0f, 0.0f,  0.0f},
        { 0.0f, 1.0f,  0.0f},
        { 0.0f, 0.0f, -1.0f},
    };
    addSkeletonWithBasis(builder, cVrm0, true, "vrm_");
    return builder.build();
}

ImportResult MockGltfImporter::importFromMemory(std::string_view label) const {
    AvatarAssetBuilder builder;
    builder.setIdentity(AssetIdentity{"00000000-0000-4000-8000-000000000102", "1.0.0"});
    builder.setMetadata(AssetMetadata{label.empty() ? "MockGLTF_Avatar" : std::string(label), "UVW Mock", "", {"mock", "gltf"}});
    builder.setSourceProvenance(SourceProvenance{"gltf", "2.0-mock", {}});

    const bool includeNeck = (label != "no_neck");
    addSkeletonWithBasis(builder, glm::mat3(1.0f), includeNeck, "gltf_");
    return builder.build();
}

ImportResult MockSlBentoImporter::importFromMemory(std::string_view label) const {
    AvatarAssetBuilder builder;
    builder.setIdentity(AssetIdentity{"00000000-0000-4000-8000-000000000103", "1.0.0"});
    builder.setMetadata(AssetMetadata{label.empty() ? "MockSL_Bento_Avatar" : std::string(label), "UVW Mock", "", {"mock", "bento"}});
    builder.setSourceProvenance(SourceProvenance{"bento", "sl-mock", {}});

    // Verified SL Bento (+X forward, +Y left, +Z up) -> UVW (+Z forward, +X left, +Y up)
    // Column-major glm::mat3(col0, col1, col2):
    const glm::mat3 cSlToUvw{
        {0.0f, 0.0f, 1.0f}, // col 0: SL +X -> UVW +Z
        {1.0f, 0.0f, 0.0f}, // col 1: SL +Y -> UVW +X
        {0.0f, 1.0f, 0.0f}, // col 2: SL +Z -> UVW +Y
    };
    addSkeletonWithBasis(builder, cSlToUvw, true, "m");
    return builder.build();
}

} // namespace uvw::import
