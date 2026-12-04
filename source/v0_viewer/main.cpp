#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <GL/gl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include <uvw/runtime/avatar/AnimationGraph.hpp>
#include <uvw/runtime/avatar/AnimationGraphPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

namespace {

using namespace uvw::avatar;
using namespace uvw::asset;
using namespace uvw::runtime::avatar;
using Clock = std::chrono::steady_clock;

struct ViewerState {
    bool running = true;
    bool motionMode = false; // false = T-Pose, true = Animated Motion
    bool showRig = true;
    int selectedJointIndex = 0;
    float yawDeg = 22.0f;
    float pitchDeg = 12.0f;
    float distance = 2.65f;
    bool dragging = false;
    POINT lastMouse{};
    int width = 1280;
    int height = 720;
    bool toggleRequested = false;
};

ViewerState gState;
GLuint gFontBase = 0;

void appendBox(
    MeshData& mesh,
    SkinningData& skin,
    JointIndex jointIdx,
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
        {0, 1, 5, 4}, // front
        {1, 2, 6, 5}, // right
        {2, 3, 7, 6}, // back
        {3, 0, 4, 7}, // left
        {4, 5, 6, 7}, // top
        {3, 2, 1, 0}, // bottom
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
            const SkinInfluence inf[1] = {{jointIdx, 1.0f}};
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

std::shared_ptr<AvatarAsset> createProxyHumanoidAsset() {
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

    // Build gray proxy body segments in BindPose model space
    appendBox(mesh, skin, hips, {0.0f, 0.90f, 0.0f}, {0.0f, 1.04f, 0.0f}, 0.145f, 0.105f);
    appendBox(mesh, skin, spine, {0.0f, 1.04f, 0.0f}, {0.0f, 1.24f, 0.0f}, 0.135f, 0.095f);
    appendBox(mesh, skin, chest, {0.0f, 1.24f, 0.0f}, {0.0f, 1.49f, 0.0f}, 0.170f, 0.110f);
    appendBox(mesh, skin, neck, {0.0f, 1.49f, 0.0f}, {0.0f, 1.59f, 0.0f}, 0.055f, 0.055f);
    appendBox(mesh, skin, head, {0.0f, 1.59f, 0.0f}, {0.0f, 1.79f, 0.0f}, 0.090f, 0.105f);

    // Left arm
    appendBox(mesh, skin, lSh, {0.06f, 1.45f, 0.0f}, {0.18f, 1.45f, 0.0f}, 0.055f, 0.055f);
    appendBox(mesh, skin, lUa, {0.18f, 1.45f, 0.0f}, {0.44f, 1.45f, 0.0f}, 0.052f, 0.052f);
    appendBox(mesh, skin, lLa, {0.44f, 1.45f, 0.0f}, {0.68f, 1.45f, 0.0f}, 0.044f, 0.044f);
    appendBox(mesh, skin, lHa, {0.68f, 1.45f, 0.0f}, {0.80f, 1.45f, 0.0f}, 0.032f, 0.048f);

    // Right arm
    appendBox(mesh, skin, rSh, {-0.06f, 1.45f, 0.0f}, {-0.18f, 1.45f, 0.0f}, 0.055f, 0.055f);
    appendBox(mesh, skin, rUa, {-0.18f, 1.45f, 0.0f}, {-0.44f, 1.45f, 0.0f}, 0.052f, 0.052f);
    appendBox(mesh, skin, rLa, {-0.44f, 1.45f, 0.0f}, {-0.68f, 1.45f, 0.0f}, 0.044f, 0.044f);
    appendBox(mesh, skin, rHa, {-0.68f, 1.45f, 0.0f}, {-0.80f, 1.45f, 0.0f}, 0.032f, 0.048f);

    // Left leg
    appendBox(mesh, skin, lUl, {0.10f, 0.90f, 0.0f}, {0.10f, 0.48f, 0.0f}, 0.072f, 0.072f);
    appendBox(mesh, skin, lLl, {0.10f, 0.48f, 0.0f}, {0.10f, 0.06f, 0.0f}, 0.056f, 0.056f);
    appendBox(mesh, skin, lFt, {0.10f, 0.06f, -0.02f}, {0.10f, 0.02f, 0.16f}, 0.050f, 0.035f);

    // Right leg
    appendBox(mesh, skin, rUl, {-0.10f, 0.90f, 0.0f}, {-0.10f, 0.48f, 0.0f}, 0.072f, 0.072f);
    appendBox(mesh, skin, rLl, {-0.10f, 0.48f, 0.0f}, {-0.10f, 0.06f, 0.0f}, 0.056f, 0.056f);
    appendBox(mesh, skin, rFt, {-0.10f, 0.06f, -0.02f}, {-0.10f, 0.02f, 0.16f}, 0.050f, 0.035f);

    mesh.submeshes = {SubmeshRange{0, static_cast<std::uint32_t>(mesh.indices.size()), 0}};
    mesh.recomputeBoundingBox();
    asset->meshes.push_back(std::move(mesh));
    asset->skinning.push_back(std::move(skin));
    return asset;
}

std::shared_ptr<AnimationClip> createWalkAndWaveClip() {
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

    // Hips subtle vertical bob + yaw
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

    // Chest counter-twist
    addRotTrack(CanonicalBones::Chest, {
        {0.0f, glm::angleAxis(-0.10f, glm::vec3(0, 1, 0))},
        {1.0f, glm::angleAxis(0.10f, glm::vec3(0, 1, 0))},
        {2.0f, glm::angleAxis(-0.10f, glm::vec3(0, 1, 0))},
    });

    // Left arm natural swing (dropped down from T-pose + swing)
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

    // Right arm raised & waving!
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

    // Legs walking stride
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

void setPerspective(float fovYDeg, float aspect, float zNear, float zFar) {
    const float f = 1.0f / std::tan(glm::radians(fovYDeg) * 0.5f);
    float m[16] = {
        f / aspect, 0, 0, 0,
        0, f, 0, 0,
        0, 0, (zFar + zNear) / (zNear - zFar), -1,
        0, 0, (2.0f * zFar * zNear) / (zNear - zFar), 0
    };
    glLoadMatrixf(m);
}

void drawText2D(int x, int y, const std::string& text) {
    if (!gFontBase || text.empty()) return;
    glRasterPos2i(x, y);
    glListBase(gFontBase);
    glCallLists(static_cast<GLsizei>(text.size()), GL_UNSIGNED_BYTE, text.data());
}

bool saveBmp(const std::string& path, int w, int h, const std::vector<std::uint8_t>& rgb) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    const std::uint32_t rowBytes = static_cast<std::uint32_t>(((w * 3 + 3) / 4) * 4);
    const std::uint32_t imgBytes = rowBytes * static_cast<std::uint32_t>(h);
    const std::uint32_t fileBytes = 54 + imgBytes;

    std::uint8_t hdr[54] = {};
    hdr[0] = 'B'; hdr[1] = 'M';
    std::memcpy(hdr + 2, &fileBytes, 4);
    hdr[10] = 54;
    hdr[14] = 40;
    std::memcpy(hdr + 18, &w, 4);
    std::memcpy(hdr + 22, &h, 4);
    hdr[26] = 1;
    hdr[28] = 24;
    std::memcpy(hdr + 34, &imgBytes, 4);
    out.write(reinterpret_cast<const char*>(hdr), 54);

    std::vector<std::uint8_t> row(rowBytes, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const std::size_t idx = static_cast<std::size_t>(y * w + x) * 3;
            row[static_cast<std::size_t>(x) * 3 + 0] = rgb[idx + 2];
            row[static_cast<std::size_t>(x) * 3 + 1] = rgb[idx + 1];
            row[static_cast<std::size_t>(x) * 3 + 2] = rgb[idx + 0];
        }
        out.write(reinterpret_cast<const char*>(row.data()), rowBytes);
    }
    return true;
}

void renderFrame(
    HDC hdc,
    const AvatarInstance& avatar,
    const AnimationGraphPlayer& player,
    double fps,
    std::vector<glm::vec3>& skinnedPos,
    std::vector<glm::vec3>& skinnedNorm) {

    const auto& asset = *avatar.asset();
    const auto& mesh = asset.meshes[0];
    const auto& skin = asset.skinning[0];
    const auto& skinMats = avatar.poseState().poseBuffer().skinMatrices();
    const auto& modelMats = avatar.poseState().poseBuffer().modelMatrices();

    skinnedPos.resize(mesh.positions.size());
    skinnedNorm.resize(mesh.normals.size());
    for (std::size_t vi = 0; vi < mesh.positions.size(); ++vi) {
        const auto infs = skin.vertexInfluences(vi);
        glm::vec3 p(0.0f);
        glm::vec3 n(0.0f);
        for (const auto& inf : infs) {
            const glm::mat4& m = skinMats[static_cast<std::size_t>(inf.jointIndex)];
            p += inf.weight * glm::vec3(m * glm::vec4(mesh.positions[vi], 1.0f));
            n += inf.weight * glm::mat3(m) * mesh.normals[vi];
        }
        skinnedPos[vi] = p;
        const float nl = glm::length(n);
        skinnedNorm[vi] = nl > 1.0e-6f ? (n / nl) : glm::vec3(0, 1, 0);
    }

    glViewport(0, 0, gState.width, gState.height);
    glClearColor(0.11f, 0.13f, 0.16f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glMatrixMode(GL_PROJECTION);
    setPerspective(45.0f, static_cast<float>(gState.width) / std::max(1, gState.height), 0.05f, 50.0f);

    glMatrixMode(GL_MODELVIEW);
    const float yaw = glm::radians(gState.yawDeg);
    const float pitch = glm::radians(gState.pitchDeg);
    const glm::vec3 target(0.0f, 0.92f, 0.0f);
    const glm::vec3 eye = target + glm::vec3(
        gState.distance * std::cos(pitch) * std::sin(yaw),
        gState.distance * std::sin(pitch),
        gState.distance * std::cos(pitch) * std::cos(yaw));
    const glm::mat4 view = glm::lookAt(eye, target, glm::vec3(0, 1, 0));
    glLoadMatrixf(&view[0][0]);

    // Ground grid
    glDisable(GL_LIGHTING);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = -6; i <= 6; ++i) {
        const float f = static_cast<float>(i) * 0.5f;
        glColor3f(i == 0 ? 0.35f : 0.22f, i == 0 ? 0.38f : 0.24f, i == 0 ? 0.44f : 0.28f);
        glVertex3f(f, 0.0f, -3.0f); glVertex3f(f, 0.0f, 3.0f);
        glVertex3f(-3.0f, 0.0f, f); glVertex3f(3.0f, 0.0f, f);
    }
    glEnd();

    // Gray Proxy Humanoid Mesh
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    const float lPos[4] = {2.0f, 3.5f, 3.0f, 1.0f};
    const float lAmb[4] = {0.35f, 0.35f, 0.38f, 1.0f};
    const float lDif[4] = {0.85f, 0.85f, 0.82f, 1.0f};
    glLightfv(GL_LIGHT0, GL_POSITION, lPos);
    glLightfv(GL_LIGHT0, GL_AMBIENT, lAmb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE, lDif);

    glColor3f(0.68f, 0.70f, 0.73f);
    glBegin(GL_TRIANGLES);
    for (std::size_t ii = 0; ii + 2 < mesh.indices.size(); ii += 3) {
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t idx = mesh.indices[ii + static_cast<std::size_t>(k)];
            glNormal3fv(&skinnedNorm[idx].x);
            glVertex3fv(&skinnedPos[idx].x);
        }
    }
    glEnd();

    // Canonical Rig overlay (drawn on top with depth disabled so bones are clearly visible)
    if (gState.showRig) {
        glDisable(GL_LIGHTING);
        glDisable(GL_DEPTH_TEST);
        glLineWidth(2.5f);
        glBegin(GL_LINES);
        for (std::size_t i = 0; i < asset.deformSkeleton.jointCount(); ++i) {
            const auto& j = asset.deformSkeleton.joint(static_cast<JointIndex>(i));
            if (j.parentIndex != kInvalidJointIndex) {
                const glm::vec3 pA = glm::vec3(modelMats[static_cast<std::size_t>(j.parentIndex)][3]);
                const glm::vec3 pB = glm::vec3(modelMats[i][3]);
                glColor3f(0.25f, 0.85f, 0.95f);
                glVertex3fv(&pA.x);
                glVertex3fv(&pB.x);
            }
        }
        glEnd();

        glPointSize(7.0f);
        glBegin(GL_POINTS);
        for (std::size_t i = 0; i < asset.deformSkeleton.jointCount(); ++i) {
            const bool sel = static_cast<int>(i) == gState.selectedJointIndex;
            if (sel) glColor3f(1.0f, 0.85f, 0.15f);
            else glColor3f(0.95f, 0.35f, 0.30f);
            const glm::vec3 pt = glm::vec3(modelMats[i][3]);
            glVertex3fv(&pt.x);
        }
        glEnd();
        glEnable(GL_DEPTH_TEST);
    }

    // 2D HUD Overlay
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, gState.width, 0, gState.height, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    char buf[256];
    const auto& selJoint = asset.deformSkeleton.joint(static_cast<JointIndex>(gState.selectedJointIndex));
    const BoneID selBoneId = asset.canonicalRig.findBone(static_cast<JointIndex>(gState.selectedJointIndex));
    const glm::vec3 selPos = glm::vec3(modelMats[static_cast<std::size_t>(gState.selectedJointIndex)][3]);

    glColor3f(0.92f, 0.95f, 1.0f);
    drawText2D(18, gState.height - 26, "UVW V0 Avatar Viewer (Win32 + OpenGL | Canonical Rig + Proxy Mesh)");
    std::snprintf(buf, sizeof(buf), "FPS: %.1f  |  Mode: %s  (Press SPACE to toggle T-Pose / Motion)",
                  fps, gState.motionMode ? "MOTION (WalkAndWave)" : "T-POSE (BindPose)");
    glColor3f(0.45f, 0.95f, 0.65f);
    drawText2D(18, gState.height - 50, buf);

    std::snprintf(buf, sizeof(buf), "Runtime: AvatarInstance=%s  GraphPlayer=%s  Time=%.2fs / %.2fs",
                  avatar.isReady() ? "Ready" : "NotReady",
                  player.isPlaying() ? "Playing" : "Stopped",
                  player.currentTime(),
                  player.duration());
    glColor3f(0.85f, 0.88f, 0.94f);
    drawText2D(18, gState.height - 74, buf);

    std::snprintf(buf, sizeof(buf), "Selected Bone [%d]: %s (BoneID=%u)  Pos=(%.2f, %.2f, %.2f)  [N: next bone, R: Rig]",
                  gState.selectedJointIndex, selJoint.name.c_str(), static_cast<unsigned>(selBoneId),
                  selPos.x, selPos.y, selPos.z);
    glColor3f(1.0f, 0.86f, 0.30f);
    drawText2D(18, gState.height - 98, buf);

    // Right panel: Canonical Bone Names list
    glColor3f(0.75f, 0.82f, 0.90f);
    drawText2D(gState.width - 240, gState.height - 26, "Canonical Rig Bones:");
    for (std::size_t i = 0; i < asset.deformSkeleton.jointCount(); ++i) {
        const bool sel = static_cast<int>(i) == gState.selectedJointIndex;
        if (sel) glColor3f(1.0f, 0.86f, 0.25f);
        else glColor3f(0.70f, 0.74f, 0.80f);
        std::snprintf(buf, sizeof(buf), "%s[%02zu] %s", sel ? "> " : "  ", i,
                      asset.deformSkeleton.joint(static_cast<JointIndex>(i)).name.c_str());
        drawText2D(gState.width - 240, gState.height - 48 - static_cast<int>(i) * 18, buf);
    }

    SwapBuffers(hdc);
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
        gState.running = false;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    case WM_SIZE:
        gState.width = std::max<int>(1, LOWORD(lp));
        gState.height = std::max<int>(1, HIWORD(lp));
        return 0;
    case WM_LBUTTONDOWN:
        gState.dragging = true;
        gState.lastMouse = {LOWORD(lp), HIWORD(lp)};
        SetCapture(hwnd);
        return 0;
    case WM_LBUTTONUP:
        gState.dragging = false;
        ReleaseCapture();
        return 0;
    case WM_MOUSEMOVE:
        if (gState.dragging) {
            const int dx = static_cast<short>(LOWORD(lp)) - gState.lastMouse.x;
            const int dy = static_cast<short>(HIWORD(lp)) - gState.lastMouse.y;
            gState.yawDeg += static_cast<float>(dx) * 0.45f;
            gState.pitchDeg = std::clamp(gState.pitchDeg + static_cast<float>(dy) * 0.35f, -60.0f, 75.0f);
            gState.lastMouse = {static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
        }
        return 0;
    case WM_MOUSEWHEEL:
        gState.distance = std::clamp(
            gState.distance - static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) * 0.002f, 1.0f, 8.0f);
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) {
            gState.running = false;
            PostQuitMessage(0);
        } else if (wp == VK_SPACE) {
            gState.toggleRequested = true;
        } else if (wp == 'T') {
            if (gState.motionMode) gState.toggleRequested = true;
        } else if (wp == 'M') {
            if (!gState.motionMode) gState.toggleRequested = true;
        } else if (wp == 'R') {
            gState.showRig = !gState.showRig;
        } else if (wp == 'N' || wp == VK_DOWN) {
            gState.selectedJointIndex = (gState.selectedJointIndex + 1) % 19;
        } else if (wp == VK_UP) {
            gState.selectedJointIndex = (gState.selectedJointIndex + 18) % 19;
        } else if (wp == VK_LEFT) {
            gState.yawDeg -= 6.0f;
        } else if (wp == VK_RIGHT) {
            gState.yawDeg += 6.0f;
        }
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmdLine, int showCmd) {
    std::string captureDir;
    if (cmdLine) {
        const char* p = std::strstr(cmdLine, "--verify-screenshots");
        if (p) {
            p += std::strlen("--verify-screenshots");
            while (*p == ' ' || *p == '\t' || *p == '"') ++p;
            while (*p && *p != ' ' && *p != '\t' && *p != '"') {
                captureDir.push_back(*p++);
            }
        }
    }

    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = "UVW_V0_VIEWER_WND";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassA(&wc);

    HWND hwnd = CreateWindowA(
        "UVW_V0_VIEWER_WND",
        "UVW V0 Avatar Viewer",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, gState.width, gState.height,
        nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;
    ShowWindow(hwnd, showCmd);

    HDC hdc = GetDC(hwnd);
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 24;
    pfd.cDepthBits = 24;
    const int pf = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pf, &pfd);
    HGLRC hglrc = wglCreateContext(hdc);
    wglMakeCurrent(hdc, hglrc);

    HFONT font = CreateFontA(
        -16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    SelectObject(hdc, font);
    gFontBase = glGenLists(256);
    wglUseFontBitmapsA(hdc, 0, 256, gFontBase);

    auto asset = createProxyHumanoidAsset();
    std::string err;
    AvatarInstance avatar = AvatarInstance::create(asset, &err);
    if (!avatar.isReady()) return 2;

    auto clip = createWalkAndWaveClip();
    AnimationGraph graph;
    graph.nodes = {
        AnimationGraphNode{1, AnimationGraphNodeKind::Clip, 0, 0, 0, 0.0f},
        AnimationGraphNode{2, AnimationGraphNodeKind::Output, 0, 1, 0, 0.0f}
    };
    graph.outputNode = 2;

    AnimationGraphPlayer player;
    player.setGraph(graph, {clip}, true);

    std::vector<glm::vec3> skinnedPos, skinnedNorm;
    auto prevTime = Clock::now();
    double fps = 60.0;
    int frameCounter = 0;

    MSG msg{};
    while (gState.running) {
        while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        const auto now = Clock::now();
        const float dt = std::clamp(std::chrono::duration<float>(now - prevTime).count(), 0.0001f, 0.1f);
        prevTime = now;
        fps = fps * 0.9 + (1.0 / std::max(dt, 0.001f)) * 0.1;

        if (gState.toggleRequested) {
            gState.toggleRequested = false;
            gState.motionMode = !gState.motionMode;
            if (gState.motionMode) {
                player.play();
            } else {
                player.stop();
                avatar.poseState().resetToBindPose();
                avatar.poseState().evaluateModelPose();
                avatar.poseState().computeSkinMatrices();
            }
        }

        if (gState.motionMode) {
            player.update(dt, avatar);
        }

        renderFrame(hdc, avatar, player, fps, skinnedPos, skinnedNorm);

        if (!captureDir.empty()) {
            ++frameCounter;
            if (frameCounter == 5) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                const int cw = std::max<int>(1, rc.right - rc.left);
                const int ch = std::max<int>(1, rc.bottom - rc.top);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                std::vector<std::uint8_t> rgb(static_cast<std::size_t>(cw * ch * 3));
                glReadPixels(0, 0, cw, ch, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
                saveBmp(captureDir + "\\v0_tpose.bmp", cw, ch, rgb);
                gState.motionMode = true;
                player.play();
                player.update(0.55f, avatar);
            } else if (frameCounter == 10) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                const int cw = std::max<int>(1, rc.right - rc.left);
                const int ch = std::max<int>(1, rc.bottom - rc.top);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                std::vector<std::uint8_t> rgb(static_cast<std::size_t>(cw * ch * 3));
                glReadPixels(0, 0, cw, ch, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
                saveBmp(captureDir + "\\v0_animated.bmp", cw, ch, rgb);
                gState.running = false;
            }
        }
        Sleep(1);
    }

    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(hglrc);
    ReleaseDC(hwnd, hdc);
    DeleteObject(font);
    return 0;
}
