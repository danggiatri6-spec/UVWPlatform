#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include <glm/glm.hpp>

#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/runtime/avatar/AnimationGraph.hpp>
#include <uvw/runtime/avatar/AnimationGraphPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

#include "../V0ProxyAvatar.hpp"

using namespace uvw::avatar;
using namespace uvw::asset;
using namespace uvw::runtime::avatar;
using namespace uvw::v0;

namespace {

glm::vec3 jointModelPos(const AvatarInstance& avatar, BoneID boneId) {
    const JointIndex ji = avatar.asset()->canonicalRig.findJoint(boneId);
    const auto& mats = avatar.poseState().poseBuffer().modelMatrices();
    return glm::vec3(mats[static_cast<std::size_t>(ji)][3]);
}

struct VertexDisplacementStats {
    float maxDelta = 0.0f;
    float meanDelta = 0.0f;
    std::size_t movedCount = 0;
};

VertexDisplacementStats computeDisplacementStats(
    const std::vector<glm::vec3>& basePos,
    const std::vector<glm::vec3>& deformedPos) {
    VertexDisplacementStats stats;
    double sum = 0.0;
    for (std::size_t i = 0; i < basePos.size(); ++i) {
        const float d = glm::length(deformedPos[i] - basePos[i]);
        stats.maxDelta = std::max(stats.maxDelta, d);
        sum += static_cast<double>(d);
        if (d > 1.0e-4f) {
            ++stats.movedCount;
        }
    }
    stats.meanDelta = basePos.empty() ? 0.0f : static_cast<float>(sum / static_cast<double>(basePos.size()));
    return stats;
}

} // namespace

TEST_CASE("V0 Audit: Canonical Rig mapping covers 19 Core bones from official 64-bone registry") {
    REQUIRE(CanonicalBoneRegistry::allBones().size() == 64);

    auto asset = createProxyHumanoidAsset();
    REQUIRE(asset->deformSkeleton.jointCount() == 19);
    REQUIRE(asset->canonicalRig.validate(asset->deformSkeleton));

    const auto caps = asset->canonicalRig.computeCapabilities();
    REQUIRE(caps.hasCoreComplete);
    REQUIRE(caps.hasChest);
    REQUIRE(caps.hasNeck);
    REQUIRE(caps.hasShoulders);
    REQUIRE_FALSE(caps.hasUpperChest);
    REQUIRE_FALSE(caps.hasToes);

    const BoneID expectedBones[19] = {
        CanonicalBones::Hips, CanonicalBones::Spine, CanonicalBones::Chest,
        CanonicalBones::Neck, CanonicalBones::Head,
        CanonicalBones::LeftShoulder, CanonicalBones::LeftUpperArm,
        CanonicalBones::LeftLowerArm, CanonicalBones::LeftHand,
        CanonicalBones::RightShoulder, CanonicalBones::RightUpperArm,
        CanonicalBones::RightLowerArm, CanonicalBones::RightHand,
        CanonicalBones::LeftUpperLeg, CanonicalBones::LeftLowerLeg, CanonicalBones::LeftFoot,
        CanonicalBones::RightUpperLeg, CanonicalBones::RightLowerLeg, CanonicalBones::RightFoot,
    };
    for (BoneID id : expectedBones) {
        const JointIndex ji = asset->canonicalRig.findJoint(id);
        REQUIRE(ji != kInvalidJointIndex);
        REQUIRE(asset->canonicalRig.findBone(ji) == id);
    }
}

TEST_CASE("V0 Audit: Bind Pose CPU skinning produces identity matrices and zero vertex displacement") {
    auto asset = createProxyHumanoidAsset();
    auto avatar = AvatarInstance::create(asset);
    REQUIRE(avatar.isReady());

    const auto& mesh = asset->meshes[0];
    const auto& skin = asset->skinning[0];
    REQUIRE(mesh.positions.size() == 19 * 24);
    REQUIRE(skin.vertexCount() == mesh.positions.size());

    std::vector<glm::vec3> skinnedPos, skinnedNorm;
    computeCpuSkinning(mesh, skin, avatar.poseState().poseBuffer().skinMatrices(), skinnedPos, skinnedNorm);

    const auto stats = computeDisplacementStats(mesh.positions, skinnedPos);
    REQUIRE(stats.maxDelta < 1.0e-5f);
    REQUIRE(stats.movedCount == 0);
}

TEST_CASE("V0 Audit: Same AvatarInstance transitions T-Pose to WalkAndWave across 6 timestamps") {
    auto asset = createProxyHumanoidAsset();
    auto avatar = AvatarInstance::create(asset);
    REQUIRE(avatar.isReady());

    const auto& mesh = asset->meshes[0];
    const auto& skin = asset->skinning[0];
    std::vector<glm::vec3> skinnedPos, skinnedNorm;

    // 1. T-Pose first on this AvatarInstance
    REQUIRE(avatar.poseState().resetToBindPose());
    computeCpuSkinning(mesh, skin, avatar.poseState().poseBuffer().skinMatrices(), skinnedPos, skinnedNorm);
    const auto tposeStats = computeDisplacementStats(mesh.positions, skinnedPos);
    REQUIRE(tposeStats.maxDelta < 1.0e-5f);

    // 2. WalkAndWave on the SAME AvatarInstance
    auto clip = createWalkAndWaveClip();
    AnimationGraph graph;
    graph.nodes = {
        AnimationGraphNode{1, AnimationGraphNodeKind::Clip, 0, 0, 0, 0.0f},
        AnimationGraphNode{2, AnimationGraphNodeKind::Output, 0, 1, 0, 0.0f}
    };
    graph.outputNode = 2;

    AnimationGraphPlayer player;
    REQUIRE(player.setGraph(graph, {clip}, true));

    const float timestamps[6] = {0.00f, 0.25f, 0.55f, 1.00f, 1.50f, 2.00f};
    std::vector<glm::vec3> posAt0, posAt2;

    for (std::size_t ti = 0; ti < 6; ++ti) {
        player.setTime(timestamps[ti]);
        REQUIRE(player.evaluateCurrentPose(avatar));
        computeCpuSkinning(mesh, skin, avatar.poseState().poseBuffer().skinMatrices(), skinnedPos, skinnedNorm);
        const auto stats = computeDisplacementStats(mesh.positions, skinnedPos);
        REQUIRE(stats.movedCount > 0);
        REQUIRE(stats.maxDelta > 0.1f);

        const glm::vec3 hips = jointModelPos(avatar, CanonicalBones::Hips);
        const glm::vec3 rHand = jointModelPos(avatar, CanonicalBones::RightHand);
        const glm::vec3 lHand = jointModelPos(avatar, CanonicalBones::LeftHand);
        const glm::vec3 lFoot = jointModelPos(avatar, CanonicalBones::LeftFoot);
        const glm::vec3 rFoot = jointModelPos(avatar, CanonicalBones::RightFoot);

        std::printf(
            "[t=%.2fs] Hips=(%.3f,%.3f,%.3f) RHand=(%.3f,%.3f,%.3f) LHand=(%.3f,%.3f,%.3f) "
            "LFoot=(%.3f,%.3f,%.3f) RFoot=(%.3f,%.3f,%.3f) | Verts moved=%zu/%zu maxDelta=%.3f meanDelta=%.3f\n",
            timestamps[ti],
            hips.x, hips.y, hips.z,
            rHand.x, rHand.y, rHand.z,
            lHand.x, lHand.y, lHand.z,
            lFoot.x, lFoot.y, lFoot.z,
            rFoot.x, rFoot.y, rFoot.z,
            stats.movedCount, mesh.positions.size(), stats.maxDelta, stats.meanDelta);

        if (ti == 0) posAt0 = skinnedPos;
        if (ti == 5) posAt2 = skinnedPos;
    }

    // Loop continuity: t=2.00s matches t=0.00s
    const auto loopDiff = computeDisplacementStats(posAt0, posAt2);
    REQUIRE(loopDiff.maxDelta < 1.0e-4f);
}

TEST_CASE("V0 Audit: Continuous multi-frame update, looping wrap, non-looping end, and determinism") {
    auto assetA = createProxyHumanoidAsset();
    auto assetB = createProxyHumanoidAsset();
    auto avatarA = AvatarInstance::create(assetA);
    auto avatarB = AvatarInstance::create(assetB);
    REQUIRE(avatarA.isReady());
    REQUIRE(avatarB.isReady());

    auto clip = createWalkAndWaveClip();
    AnimationGraph graph;
    graph.nodes = {
        AnimationGraphNode{1, AnimationGraphNodeKind::Clip, 0, 0, 0, 0.0f},
        AnimationGraphNode{2, AnimationGraphNodeKind::Output, 0, 1, 0, 0.0f}
    };
    graph.outputNode = 2;

    // Looping multi-frame continuous update (20 * 0.15s = 3.0s -> wraps to 1.0s)
    AnimationGraphPlayer playerA, playerB;
    REQUIRE(playerA.setGraph(graph, {clip}, true));
    REQUIRE(playerB.setGraph(graph, {clip}, true));
    playerA.play();
    playerB.play();

    for (int f = 0; f < 20; ++f) {
        REQUIRE(playerA.update(0.15f, avatarA));
        REQUIRE(playerB.update(0.15f, avatarB));
    }
    REQUIRE(playerA.isPlaying());
    REQUIRE_THAT(playerA.currentTime(), Catch::Matchers::WithinAbs(1.0f, 1.0e-4f));

    std::vector<glm::vec3> posA, normA, posB, normB;
    computeCpuSkinning(assetA->meshes[0], assetA->skinning[0],
                       avatarA.poseState().poseBuffer().skinMatrices(), posA, normA);
    computeCpuSkinning(assetB->meshes[0], assetB->skinning[0],
                       avatarB.poseState().poseBuffer().skinMatrices(), posB, normB);
    REQUIRE(computeDisplacementStats(posA, posB).maxDelta == 0.0f);

    // Non-looping end clamping
    AnimationGraphPlayer nonLoop;
    REQUIRE(nonLoop.setGraph(graph, {clip}, false));
    nonLoop.play();
    REQUIRE(nonLoop.update(2.5f, avatarA));
    REQUIRE_FALSE(nonLoop.isPlaying());
    REQUIRE_THAT(nonLoop.currentTime(), Catch::Matchers::WithinAbs(2.0f, 1.0e-5f));
}
