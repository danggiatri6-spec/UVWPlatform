#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

namespace uvw::v0 {

inline void appendProxyBox(
    uvw::asset::MeshData& mesh,
    uvw::asset::SkinningData& skin,
    uvw::avatar::JointIndex jointIdx,
    const glm::vec3& p0,
    const glm::vec3& p1,
    float radiusX,
    float radiusZ) {

    const glm::vec3 dir = p1 - p0;
    const float len = glm::length(dir);
    glm::vec3 yAxis = len > 1.0e-5f ? (dir / len) : glm::vec3(0, 1, 0);
    glm::vec3 ref = std::abs(yAxis.z) < 0.9f ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
    glm::vec3 xAxis = glm::normalize(glm::cross(yAxis, ref));
    glm::vec3 zAxis = glm::normalize(glm::cross(xAxis, yAxis));

    const glm::vec3 corners[8] = {
        p0 - xAxis * radiusX - zAxis * radiusZ,
        p0 + xAxis * radiusX - zAxis * radiusZ,
        p0 + xAxis * radiusX + zAxis * radiusZ,
        p0 - xAxis * radiusX + zAxis * radiusZ,
        p1 - xAxis * (radiusX * 0.85f) - zAxis * (radiusZ * 0.85f),
        p1 + xAxis * (radiusX * 0.85f) - zAxis * (radiusZ * 0.85f),
        p1 + xAxis * (radiusX * 0.85f) + zAxis * (radiusZ * 0.85f),
        p1 - xAxis * (radiusX * 0.85f) + zAxis * (radiusZ * 0.85f),
    };

    const int faces[6][4] = {
        {0, 1, 5, 4},
        {1, 2, 6, 5},
        {2, 3, 7, 6},
        {3, 0, 4, 7},
        {4, 5, 6, 7},
        {3, 2, 1, 0},
    };

    for (const auto& f : faces) {
        const glm::vec3& a = corners[f[0]];
        const glm::vec3& b = corners[f[1]];
        const glm::vec3& c = corners[f[2]];
        const glm::vec3& d = corners[f[3]];
        const glm::vec3 n = glm::normalize(glm::cross(b - a, c - a));
        const std::uint32_t base = static_cast<std::uint32_t>(mesh.positions.size());

        mesh.positions.push_back(a);
        mesh.positions.push_back(b);
        mesh.positions.push_back(c);
        mesh.positions.push_back(d);
        for (int i = 0; i < 4; ++i) {
            mesh.normals.push_back(n);
            const uvw::asset::SkinInfluence inf[1] = {{jointIdx, 1.0f}};
            skin.addVertexInfluences(inf);
        }
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 3);
    }
}

inline std::shared_ptr<uvw::asset::AvatarAsset> createProxyHumanoidAsset() {
    using namespace uvw::avatar;
    using namespace uvw::asset;

    auto asset = std::make_shared<AvatarAsset>();
    asset->origin = AvatarOrigin::ImportedExternal;
    asset->identity.avatarUuid = "00000000-0000-4000-8000-0000000000a0";
    asset->identity.schemaVersion = "1.0.0";
    asset->metadata.displayName = "UVW_V0_ProxyHumanoid";

    auto& s = asset->deformSkeleton;
    const JointIndex hips = s.addJoint("Hips", kInvalidJointIndex, Transform{{0.0f, 0.96f, 0.0f}});
    const JointIndex spine = s.addJoint("Spine", hips, Transform{{0.0f, 0.14f, 0.0f}});
    const JointIndex chest = s.addJoint("Chest", spine, Transform{{0.0f, 0.18f, 0.0f}});
    const JointIndex neck = s.addJoint("Neck", chest, Transform{{0.0f, 0.22f, 0.0f}});
    const JointIndex head = s.addJoint("Head", neck, Transform{{0.0f, 0.09f, 0.0f}});

    const JointIndex lSh = s.addJoint("LeftShoulder", chest, Transform{{0.06f, 0.17f, 0.0f}});
    const JointIndex lUa = s.addJoint("LeftUpperArm", lSh, Transform{{0.12f, 0.0f, 0.0f}});
    const JointIndex lLa = s.addJoint("LeftLowerArm", lUa, Transform{{0.26f, 0.0f, 0.0f}});
    const JointIndex lHa = s.addJoint("LeftHand", lLa, Transform{{0.24f, 0.0f, 0.0f}});

    const JointIndex rSh = s.addJoint("RightShoulder", chest, Transform{{-0.06f, 0.17f, 0.0f}});
    const JointIndex rUa = s.addJoint("RightUpperArm", rSh, Transform{{-0.12f, 0.0f, 0.0f}});
    const JointIndex rLa = s.addJoint("RightLowerArm", rUa, Transform{{-0.26f, 0.0f, 0.0f}});
    const JointIndex rHa = s.addJoint("RightHand", rLa, Transform{{-0.24f, 0.0f, 0.0f}});

    const JointIndex lUl = s.addJoint("LeftUpperLeg", hips, Transform{{0.10f, -0.06f, 0.0f}});
    const JointIndex lLl = s.addJoint("LeftLowerLeg", lUl, Transform{{0.0f, -0.42f, 0.0f}});
    const JointIndex lFt = s.addJoint("LeftFoot", lLl, Transform{{0.0f, -0.42f, 0.0f}});

    const JointIndex rUl = s.addJoint("RightUpperLeg", hips, Transform{{-0.10f, -0.06f, 0.0f}});
    const JointIndex rLl = s.addJoint("RightLowerLeg", rUl, Transform{{0.0f, -0.42f, 0.0f}});
    const JointIndex rFt = s.addJoint("RightFoot", rLl, Transform{{0.0f, -0.42f, 0.0f}});

    auto& rig = asset->canonicalRig;
    rig.bind(CanonicalBones::Hips, hips);
    rig.bind(CanonicalBones::Spine, spine);
    rig.bind(CanonicalBones::Chest, chest);
    rig.bind(CanonicalBones::Neck, neck);
    rig.bind(CanonicalBones::Head, head);
    rig.bind(CanonicalBones::LeftShoulder, lSh);
    rig.bind(CanonicalBones::LeftUpperArm, lUa);
    rig.bind(CanonicalBones::LeftLowerArm, lLa);
    rig.bind(CanonicalBones::LeftHand, lHa);
    rig.bind(CanonicalBones::RightShoulder, rSh);
    rig.bind(CanonicalBones::RightUpperArm, rUa);
    rig.bind(CanonicalBones::RightLowerArm, rLa);
    rig.bind(CanonicalBones::RightHand, rHa);
    rig.bind(CanonicalBones::LeftUpperLeg, lUl);
    rig.bind(CanonicalBones::LeftLowerLeg, lLl);
    rig.bind(CanonicalBones::LeftFoot, lFt);
    rig.bind(CanonicalBones::RightUpperLeg, rUl);
    rig.bind(CanonicalBones::RightLowerLeg, rLl);
    rig.bind(CanonicalBones::RightFoot, rFt);

    (void)asset->bindPose.buildFromSkeleton(asset->deformSkeleton);
    asset->canonicalRefPose = CanonicalReferencePose::buildCanonicalTPose();

    MaterialData mat;
    mat.name = "GrayProxySkin";
    mat.baseColorFactor = glm::vec4(0.68f, 0.70f, 0.73f, 1.0f);
    asset->materials.push_back(mat);

    MeshData mesh;
    mesh.name = "ProxyHumanoidMesh";
    SkinningData skin;
    skin.meshIndex = 0;

    appendProxyBox(mesh, skin, hips, {0.0f, 0.90f, 0.0f}, {0.0f, 1.04f, 0.0f}, 0.145f, 0.105f);
    appendProxyBox(mesh, skin, spine, {0.0f, 1.04f, 0.0f}, {0.0f, 1.24f, 0.0f}, 0.135f, 0.095f);
    appendProxyBox(mesh, skin, chest, {0.0f, 1.24f, 0.0f}, {0.0f, 1.49f, 0.0f}, 0.170f, 0.110f);
    appendProxyBox(mesh, skin, neck, {0.0f, 1.49f, 0.0f}, {0.0f, 1.59f, 0.0f}, 0.055f, 0.055f);
    appendProxyBox(mesh, skin, head, {0.0f, 1.59f, 0.0f}, {0.0f, 1.79f, 0.0f}, 0.090f, 0.105f);

    appendProxyBox(mesh, skin, lSh, {0.06f, 1.45f, 0.0f}, {0.18f, 1.45f, 0.0f}, 0.055f, 0.055f);
    appendProxyBox(mesh, skin, lUa, {0.18f, 1.45f, 0.0f}, {0.44f, 1.45f, 0.0f}, 0.052f, 0.052f);
    appendProxyBox(mesh, skin, lLa, {0.44f, 1.45f, 0.0f}, {0.68f, 1.45f, 0.0f}, 0.044f, 0.044f);
    appendProxyBox(mesh, skin, lHa, {0.68f, 1.45f, 0.0f}, {0.80f, 1.45f, 0.0f}, 0.032f, 0.048f);

    appendProxyBox(mesh, skin, rSh, {-0.06f, 1.45f, 0.0f}, {-0.18f, 1.45f, 0.0f}, 0.055f, 0.055f);
    appendProxyBox(mesh, skin, rUa, {-0.18f, 1.45f, 0.0f}, {-0.44f, 1.45f, 0.0f}, 0.052f, 0.052f);
    appendProxyBox(mesh, skin, rLa, {-0.44f, 1.45f, 0.0f}, {-0.68f, 1.45f, 0.0f}, 0.044f, 0.044f);
    appendProxyBox(mesh, skin, rHa, {-0.68f, 1.45f, 0.0f}, {-0.80f, 1.45f, 0.0f}, 0.032f, 0.048f);

    appendProxyBox(mesh, skin, lUl, {0.10f, 0.90f, 0.0f}, {0.10f, 0.48f, 0.0f}, 0.072f, 0.072f);
    appendProxyBox(mesh, skin, lLl, {0.10f, 0.48f, 0.0f}, {0.10f, 0.06f, 0.0f}, 0.056f, 0.056f);
    appendProxyBox(mesh, skin, lFt, {0.10f, 0.06f, -0.02f}, {0.10f, 0.02f, 0.16f}, 0.050f, 0.035f);

    appendProxyBox(mesh, skin, rUl, {-0.10f, 0.90f, 0.0f}, {-0.10f, 0.48f, 0.0f}, 0.072f, 0.072f);
    appendProxyBox(mesh, skin, rLl, {-0.10f, 0.48f, 0.0f}, {-0.10f, 0.06f, 0.0f}, 0.056f, 0.056f);
    appendProxyBox(mesh, skin, rFt, {-0.10f, 0.06f, -0.02f}, {-0.10f, 0.02f, 0.16f}, 0.050f, 0.035f);

    mesh.submeshes = {SubmeshRange{0, static_cast<std::uint32_t>(mesh.indices.size()), 0}};
    mesh.recomputeBoundingBox();
    asset->meshes.push_back(std::move(mesh));
    asset->skinning.push_back(std::move(skin));
    return asset;
}

inline std::shared_ptr<uvw::runtime::avatar::AnimationClip> createWalkAndWaveClip() {
    using namespace uvw::avatar;
    using namespace uvw::runtime::avatar;

    auto clip = std::make_shared<AnimationClip>();
    clip->clipId = "v0_walk_and_wave";
    clip->displayName = "WalkAndWave";
    clip->durationSeconds = 2.0f;

    auto addRotTrack = [&](BoneID id, std::vector<KeyframeQuat> keys) {
        BoneTrack t;
        t.targetBoneId = id;
        t.rotations = std::move(keys);
        clip->tracks.push_back(std::move(t));
    };

    {
        BoneTrack hips;
        hips.targetBoneId = CanonicalBones::Hips;
        hips.translations = {
            {0.0f, {0.0f, 0.96f, 0.0f}},
            {0.5f, {0.0f, 0.99f, 0.0f}},
            {1.0f, {0.0f, 0.96f, 0.0f}},
            {1.5f, {0.0f, 0.99f, 0.0f}},
            {2.0f, {0.0f, 0.96f, 0.0f}},
        };
        hips.rotations = {
            {0.0f, glm::angleAxis(0.08f, glm::vec3(0, 1, 0))},
            {1.0f, glm::angleAxis(-0.08f, glm::vec3(0, 1, 0))},
            {2.0f, glm::angleAxis(0.08f, glm::vec3(0, 1, 0))},
        };
        clip->tracks.push_back(std::move(hips));
    }

    addRotTrack(CanonicalBones::Chest, {
        {0.0f, glm::angleAxis(-0.10f, glm::vec3(0, 1, 0))},
        {1.0f, glm::angleAxis(0.10f, glm::vec3(0, 1, 0))},
        {2.0f, glm::angleAxis(-0.10f, glm::vec3(0, 1, 0))},
    });

    const glm::quat lDrop = glm::angleAxis(-1.15f, glm::vec3(0, 0, 1));
    addRotTrack(CanonicalBones::LeftUpperArm, {
        {0.0f, glm::angleAxis(-0.35f, glm::vec3(0, 1, 0)) * lDrop},
        {1.0f, glm::angleAxis(0.35f, glm::vec3(0, 1, 0)) * lDrop},
        {2.0f, glm::angleAxis(-0.35f, glm::vec3(0, 1, 0)) * lDrop},
    });
    addRotTrack(CanonicalBones::LeftLowerArm, {
        {0.0f, glm::angleAxis(-0.35f, glm::vec3(0, 1, 0))},
        {1.0f, glm::angleAxis(-0.15f, glm::vec3(0, 1, 0))},
        {2.0f, glm::angleAxis(-0.35f, glm::vec3(0, 1, 0))},
    });

    const glm::quat rRaise = glm::angleAxis(-0.65f, glm::vec3(0, 0, 1));
    addRotTrack(CanonicalBones::RightUpperArm, {
        {0.0f, rRaise},
        {1.0f, glm::angleAxis(-0.85f, glm::vec3(0, 0, 1))},
        {2.0f, rRaise},
    });
    addRotTrack(CanonicalBones::RightLowerArm, {
        {0.0f, glm::angleAxis(-0.90f, glm::vec3(0, 0, 1))},
        {0.5f, glm::angleAxis(-1.45f, glm::vec3(0, 0, 1))},
        {1.0f, glm::angleAxis(-0.85f, glm::vec3(0, 0, 1))},
        {1.5f, glm::angleAxis(-1.45f, glm::vec3(0, 0, 1))},
        {2.0f, glm::angleAxis(-0.90f, glm::vec3(0, 0, 1))},
    });

    addRotTrack(CanonicalBones::LeftUpperLeg, {
        {0.0f, glm::angleAxis(-0.45f, glm::vec3(1, 0, 0))},
        {1.0f, glm::angleAxis(0.45f, glm::vec3(1, 0, 0))},
        {2.0f, glm::angleAxis(-0.45f, glm::vec3(1, 0, 0))},
    });
    addRotTrack(CanonicalBones::LeftLowerLeg, {
        {0.0f, glm::angleAxis(0.15f, glm::vec3(1, 0, 0))},
        {0.5f, glm::angleAxis(0.80f, glm::vec3(1, 0, 0))},
        {1.0f, glm::angleAxis(0.10f, glm::vec3(1, 0, 0))},
        {2.0f, glm::angleAxis(0.15f, glm::vec3(1, 0, 0))},
    });
    addRotTrack(CanonicalBones::RightUpperLeg, {
        {0.0f, glm::angleAxis(0.45f, glm::vec3(1, 0, 0))},
        {1.0f, glm::angleAxis(-0.45f, glm::vec3(1, 0, 0))},
        {2.0f, glm::angleAxis(0.45f, glm::vec3(1, 0, 0))},
    });
    addRotTrack(CanonicalBones::RightLowerLeg, {
        {0.0f, glm::angleAxis(0.10f, glm::vec3(1, 0, 0))},
        {1.0f, glm::angleAxis(0.15f, glm::vec3(1, 0, 0))},
        {1.5f, glm::angleAxis(0.80f, glm::vec3(1, 0, 0))},
        {2.0f, glm::angleAxis(0.10f, glm::vec3(1, 0, 0))},
    });

    return clip;
}

inline void computeCpuSkinning(
    const uvw::asset::MeshData& mesh,
    const uvw::asset::SkinningData& skin,
    const std::vector<glm::mat4>& skinMats,
    std::vector<glm::vec3>& outPositions,
    std::vector<glm::vec3>& outNormals) {

    outPositions.resize(mesh.positions.size());
    outNormals.resize(mesh.normals.size());
    for (std::size_t vi = 0; vi < mesh.positions.size(); ++vi) {
        const auto infs = skin.vertexInfluences(vi);
        glm::vec3 p(0.0f);
        glm::vec3 n(0.0f);
        for (const auto& inf : infs) {
            const glm::mat4& m = skinMats[static_cast<std::size_t>(inf.jointIndex)];
            p += inf.weight * glm::vec3(m * glm::vec4(mesh.positions[vi], 1.0f));
            n += inf.weight * glm::mat3(m) * mesh.normals[vi];
        }
        outPositions[vi] = p;
        const float nl = glm::length(n);
        outNormals[vi] = nl > 1.0e-6f ? (n / nl) : glm::vec3(0, 1, 0);
    }
}

} // namespace uvw::v0
