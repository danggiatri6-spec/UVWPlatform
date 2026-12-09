#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>

#include <uvw/avatar/CanonicalBoneRegistry.hpp>
#include <uvw/overte/OvertePoseBridge.hpp>
#include <uvw/runtime/avatar/AnimationClip.hpp>
#include <uvw/runtime/avatar/AnimationGraph.hpp>
#include <uvw/runtime/avatar/AnimationGraphPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

namespace {

using uvw::asset::AvatarAsset;
using uvw::asset::AvatarOrigin;
using uvw::asset::MaterialData;
using uvw::asset::MeshData;
using uvw::asset::SkinInfluence;
using uvw::asset::SkinningData;
using uvw::asset::SubmeshRange;
using uvw::avatar::BoneID;
using uvw::avatar::CanonicalReferencePose;
using uvw::avatar::JointIndex;
using uvw::avatar::kInvalidJointIndex;
using uvw::avatar::Transform;
using uvw::overte::buildOverteSkeletonMapping;
using uvw::overte::IOverteJointStateSink;
using uvw::overte::OverteJointDescriptor;
using uvw::overte::OverteMappingOptions;
using uvw::overte::OvertePoseBridge;
using uvw::overte::OverteSkeletonMapping;
using uvw::runtime::avatar::AnimationClip;
using uvw::runtime::avatar::AnimationGraph;
using uvw::runtime::avatar::AnimationGraphNode;
using uvw::runtime::avatar::AnimationGraphNodeKind;
using uvw::runtime::avatar::AnimationGraphPlayer;
using uvw::runtime::avatar::AvatarInstance;
using uvw::runtime::avatar::BoneTrack;
namespace CanonicalBones = uvw::avatar::CanonicalBones;

class MockOverteJointSink final : public IOverteJointStateSink {
public:
    struct RecordedState {
        bool valid = false;
        glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
        glm::vec3 translation{0.0f, 0.0f, 0.0f};
        float priority = 0.0f;
        std::size_t updateCount = 0;
    };

    explicit MockOverteJointSink(std::size_t jointCount)
        : _states(jointCount) {}

    bool loaded = true;
    bool renderable = true;
    bool owningThread = true;
    std::size_t totalCalls = 0;
    std::size_t totalClearCalls = 0;

    [[nodiscard]] bool isLoaded() const noexcept override { return loaded; }
    [[nodiscard]] bool isRenderable() const noexcept override { return renderable; }
    [[nodiscard]] bool isOwningThread() const noexcept override { return owningThread; }
    [[nodiscard]] std::size_t modelJointCount() const noexcept override { return _states.size(); }

    void setJointState(
        int index,
        bool valid,
        const glm::quat& rotation,
        const glm::vec3& translation,
        float priority) override {
        ++totalCalls;
        if (index >= 0 && static_cast<std::size_t>(index) < _states.size()) {
            auto& entry = _states[static_cast<std::size_t>(index)];
            entry.valid = valid;
            entry.rotation = rotation;
            entry.translation = translation;
            entry.priority = priority;
            ++entry.updateCount;
        }
    }

    void clearJointState(int index) override {
        ++totalClearCalls;
        if (index >= 0 && static_cast<std::size_t>(index) < _states.size()) {
            _states[static_cast<std::size_t>(index)] = RecordedState{};
        }
    }

    [[nodiscard]] const RecordedState& state(std::size_t index) const {
        return _states.at(index);
    }

private:
    std::vector<RecordedState> _states;
};

std::shared_ptr<AvatarAsset> makeHumanoidTestAsset(bool swapNeckOrder = false) {
    auto asset = std::make_shared<AvatarAsset>();
    asset->origin = AvatarOrigin::ImportedExternal;
    asset->identity.avatarUuid = "00000000-0000-4000-8000-0000000000cc";
    asset->identity.schemaVersion = "1.0.0";
    asset->metadata.displayName = "OverteBridgeTestAvatar";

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

    REQUIRE(asset->canonicalRig.bind(CanonicalBones::Hips, hips));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::Spine, spine));
    if (swapNeckOrder) {
        // Bind Neck instead of Head on joint 2 to produce an identical joint count (15) with different BoneID identity.
        REQUIRE(asset->canonicalRig.bind(CanonicalBones::Neck, head));
    } else {
        REQUIRE(asset->canonicalRig.bind(CanonicalBones::Head, head));
    }
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::LeftUpperArm, lua));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::LeftLowerArm, lla));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::LeftHand, lh));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::RightUpperArm, rua));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::RightLowerArm, rla));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::RightHand, rh));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::LeftUpperLeg, lul));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::LeftLowerLeg, lll));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::LeftFoot, lf));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::RightUpperLeg, rul));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::RightLowerLeg, rll));
    REQUIRE(asset->canonicalRig.bind(CanonicalBones::RightFoot, rf));

    REQUIRE(asset->bindPose.buildFromSkeleton(asset->deformSkeleton));
    asset->canonicalRefPose = CanonicalReferencePose::buildCanonicalTPose();

    MaterialData mat;
    mat.name = "BodyMat";
    asset->materials.push_back(mat);

    MeshData mesh;
    mesh.name = "BodyMesh";
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.normals = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    mesh.indices = {0, 1, 2};
    mesh.submeshes = {SubmeshRange{0, 3, 0}};
    mesh.recomputeBoundingBox();
    asset->meshes.push_back(std::move(mesh));

    SkinningData skin;
    skin.meshIndex = 0;
    for (int v = 0; v < 3; ++v) {
        const SkinInfluence inf[1] = {{hips, 1.0f}};
        skin.addVertexInfluences(inf);
    }
    asset->skinning.push_back(std::move(skin));

    return asset;
}

std::vector<OverteJointDescriptor> makeOverteJointsInSameOrder(const AvatarAsset& asset) {
    std::vector<OverteJointDescriptor> result;
    result.reserve(asset.deformSkeleton.jointCount());
    for (const auto& j : asset.deformSkeleton.joints()) {
        result.push_back(OverteJointDescriptor{j.name, j.parentIndex});
    }
    return result;
}

std::vector<OverteJointDescriptor> makeReorderedOverteJoints(const AvatarAsset& asset) {
    // Reverse joint order in Overte HFM while preserving parentIndex references to the new positions.
    const std::size_t n = asset.deformSkeleton.jointCount();
    std::vector<OverteJointDescriptor> result(n);
    for (std::size_t src = 0; src < n; ++src) {
        const std::size_t dst = n - 1 - src;
        const auto& j = asset.deformSkeleton.joints()[src];
        const int newParent = (j.parentIndex == kInvalidJointIndex)
            ? -1
            : static_cast<int>(n - 1 - static_cast<std::size_t>(j.parentIndex));
        result[dst] = OverteJointDescriptor{j.name, newParent};
    }
    return result;
}

std::shared_ptr<AnimationClip> makeClip(
    const std::string& name,
    BoneID boneId,
    const glm::vec3& startPos,
    const glm::vec3& endPos,
    float duration = 1.0f) {

    auto clip = std::make_shared<AnimationClip>();
    clip->clipId = name;
    clip->displayName = name;
    clip->durationSeconds = duration;

    BoneTrack track;
    track.targetBoneId = boneId;
    track.translations = {
        {0.0f, startPos},
        {duration, endPos},
    };
    clip->tracks.push_back(std::move(track));
    return clip;
}

AnimationGraph makeSingleClipGraph(std::size_t clipIndex = 0) {
    AnimationGraph graph;
    AnimationGraphNode clipNode;
    clipNode.id = 1;
    clipNode.kind = AnimationGraphNodeKind::Clip;
    clipNode.clipIndex = clipIndex;

    AnimationGraphNode outNode;
    outNode.id = 2;
    outNode.kind = AnimationGraphNodeKind::Output;
    outNode.inputA = 1;

    graph.nodes = {clipNode, outNode};
    graph.outputNode = 2;
    return graph;
}

} // namespace

TEST_CASE("OvertePoseBridge maps normal and reordered skeletons accurately", "[overte][pose]") {
    auto asset = makeHumanoidTestAsset();
    std::string initError;
    AvatarInstance avatar = AvatarInstance::create(asset, &initError);
    INFO("initError: " << initError);
    REQUIRE(avatar.isReady());

    // Reordered Overte target joints (reversed relative to UVW deformSkeleton)
    auto reorderedOverteJoints = makeReorderedOverteJoints(*asset);
    const std::size_t n = asset->deformSkeleton.jointCount();

    OverteSkeletonMapping mapping;
    std::string error;
    REQUIRE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        reorderedOverteJoints,
        OverteMappingOptions{},
        mapping,
        &error));
    REQUIRE(error.empty());
    REQUIRE(mapping.mappedJointCount == n);

    OvertePoseBridge bridge;
    REQUIRE(bridge.initialize(std::move(mapping), 1, &error));

    // Modify source joint 3 (LeftUpperArm) -> must map to Overte index (n - 1 - 3)
    Transform t = avatar.poseState().localTransform(3);
    t.translation = {0.5f, 0.7f, -0.2f};
    t.rotation = glm::angleAxis(0.5f, glm::vec3(0.0f, 1.0f, 0.0f));
    REQUIRE(avatar.poseState().setLocalTransform(3, t));

    MockOverteJointSink sink(n);
    REQUIRE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));

    const std::size_t mappedLuaIndex = n - 1 - 3;
    const std::size_t mappedHipsIndex = n - 1;
    REQUIRE(sink.state(mappedLuaIndex).valid);
    REQUIRE(sink.state(mappedLuaIndex).translation.x == Catch::Approx(0.5f));
    REQUIRE(sink.state(mappedLuaIndex).translation.y == Catch::Approx(0.7f));
    REQUIRE(sink.state(mappedLuaIndex).translation.z == Catch::Approx(-0.2f));
    REQUIRE(sink.state(mappedHipsIndex).translation.y == Catch::Approx(1.0f));
}

TEST_CASE("OvertePoseBridge handles missing joints and skeleton mismatches safely", "[overte][mapping]") {
    auto asset = makeHumanoidTestAsset(false);
    auto incompleteOverteJoints = makeOverteJointsInSameOrder(*asset);
    incompleteOverteJoints.pop_back(); // Drop RightFoot

    OverteSkeletonMapping mapping;
    std::string error;
    // Strict mode rejects missing target joint
    REQUIRE_FALSE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        incompleteOverteJoints,
        OverteMappingOptions{false, true},
        mapping,
        &error));
    REQUIRE_FALSE(error.empty());

    // Optional missing-joint mode maps present joints and records warning
    error.clear();
    REQUIRE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        incompleteOverteJoints,
        OverteMappingOptions{true, true},
        mapping,
        &error));
    REQUIRE(mapping.mappedJointCount == asset->deformSkeleton.jointCount() - 1);
    REQUIRE(mapping.missingTargetJointCount == 1);
    REQUIRE_FALSE(mapping.warnings.empty());

    OvertePoseBridge bridge;
    REQUIRE(bridge.initialize(std::move(mapping), 1, &error));

    // Same joint count (15) but different BoneID identity (Neck instead of Head) must be rejected!
    auto otherAsset = makeHumanoidTestAsset(true);
    // Note: AvatarInstance::create validates required core bones; construct a minimal RuntimePoseState directly
    uvw::runtime::avatar::RuntimePoseState mismatchedPose;
    REQUIRE(mismatchedPose.initialize(otherAsset));

    MockOverteJointSink sink(incompleteOverteJoints.size());
    REQUIRE_FALSE(bridge.applyPose(mismatchedPose, sink, 1.0f, &error));
    REQUIRE(sink.totalCalls == 0);
}

TEST_CASE("OvertePoseBridge validates invalid rotations, NaN/Inf, and unsupported runtime scale", "[overte][validation]") {
    auto asset = makeHumanoidTestAsset();
    AvatarInstance avatar = AvatarInstance::create(asset);
    REQUIRE(avatar.isReady());

    auto overteJoints = makeOverteJointsInSameOrder(*asset);
    OverteSkeletonMapping mapping;
    std::string error;
    REQUIRE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        overteJoints,
        OverteMappingOptions{},
        mapping,
        &error));

    OvertePoseBridge bridge;
    REQUIRE(bridge.initialize(std::move(mapping), 1, &error));
    MockOverteJointSink sink(overteJoints.size());

    SECTION("Zero-length quaternion rejected") {
        Transform t = avatar.poseState().localTransform(0);
        t.rotation = glm::quat(0.0f, 0.0f, 0.0f, 0.0f);
        REQUIRE(avatar.poseState().setLocalTransform(0, t));
        REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));
        REQUIRE(sink.totalCalls == 0);
    }

    SECTION("NaN rotation rejected") {
        Transform t = avatar.poseState().localTransform(0);
        t.rotation.w = std::numeric_limits<float>::quiet_NaN();
        REQUIRE(avatar.poseState().setLocalTransform(0, t));
        REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));
        REQUIRE(sink.totalCalls == 0);
    }

    SECTION("Negative and runtime-changed scale rejected") {
        Transform t = avatar.poseState().localTransform(1);
        t.scale = glm::vec3(-1.0f, 1.0f, 1.0f);
        REQUIRE(avatar.poseState().setLocalTransform(1, t));
        REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));
        REQUIRE(sink.totalCalls == 0);

        t.scale = glm::vec3(1.5f, 1.5f, 1.5f);
        REQUIRE(avatar.poseState().setLocalTransform(1, t));
        REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));
        REQUIRE(sink.totalCalls == 0);
    }
}

TEST_CASE("OvertePoseBridge drives play, pause, stop/BindPose restore, clip switch, and loop boundaries", "[overte][animation]") {
    auto asset = makeHumanoidTestAsset();
    AvatarInstance avatar = AvatarInstance::create(asset);
    REQUIRE(avatar.isReady());

    auto overteJoints = makeOverteJointsInSameOrder(*asset);
    OverteSkeletonMapping mapping;
    std::string error;
    REQUIRE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        overteJoints,
        OverteMappingOptions{},
        mapping,
        &error));

    OvertePoseBridge bridge;
    REQUIRE(bridge.initialize(std::move(mapping), 1, &error));
    MockOverteJointSink sink(overteJoints.size());

    auto clipA = makeClip("MoveSpine", CanonicalBones::Spine, {0.0f, 0.2f, 0.0f}, {0.0f, 1.2f, 0.0f}, 1.0f);
    auto clipB = makeClip("MoveArm", CanonicalBones::LeftUpperArm, {0.2f, 0.3f, 0.0f}, {1.2f, 0.3f, 0.0f}, 1.0f);

    AnimationGraphPlayer player;
    REQUIRE(player.setGraph(makeSingleClipGraph(0), {clipA}, true));
    player.setSpeed(2.0f);
    player.play();

    // Advance 0.25s at 2x speed -> 0.5s -> Spine (index 1) Y = 0.7
    const bool stepped = bridge.stepGraphAnimation(player, 0.25f, avatar, sink, 1.0f, &error);
    INFO("step error: " << error);
    REQUIRE(stepped);
    REQUIRE(sink.state(1).translation.y == Catch::Approx(0.7f));

    // Pause -> holds 0.7 even if stepGraphAnimation is called
    player.pause();
    const std::size_t callsBeforePauseStep = sink.totalCalls;
    REQUIRE(bridge.stepGraphAnimation(player, 0.5f, avatar, sink, 1.0f, &error));
    REQUIRE(sink.totalCalls == callsBeforePauseStep);
    REQUIRE(sink.state(1).translation.y == Catch::Approx(0.7f));

    // Resume + loop wrap: 0.5s + (0.4s * 2.0) = 1.3s -> wraps to 0.3s -> Spine Y = 0.5
    player.play();
    REQUIRE(bridge.stepGraphAnimation(player, 0.4f, avatar, sink, 1.0f, &error));
    REQUIRE(sink.state(1).translation.y == Catch::Approx(0.5f));

    // Stop -> clear Overte overrides so its AnimSkeleton default pose is restored.
    REQUIRE(bridge.stopGraphAnimation(player, avatar, sink, 1.0f, &error));
    REQUIRE(sink.totalClearCalls == overteJoints.size());
    REQUIRE_FALSE(sink.state(1).valid);
    REQUIRE_FALSE(bridge.hasActivePose());

    // Switch to Clip B (animates LeftUpperArm index 3 only) -> Spine must remain at BindPose (0.2), no residual pose!
    REQUIRE(player.setGraph(makeSingleClipGraph(0), {clipB}, true));
    player.setSpeed(1.0f);
    player.play();
    REQUIRE(bridge.stepGraphAnimation(player, 0.5f, avatar, sink, 1.0f, &error));
    REQUIRE(sink.state(1).translation.y == Catch::Approx(0.2f));
    REQUIRE(sink.state(3).translation.x == Catch::Approx(0.7f));
}

TEST_CASE("OvertePoseBridge enforces thread affinity, destruction lifecycle, model switching, and invalid inputs", "[overte][lifecycle]") {
    auto asset = makeHumanoidTestAsset();
    AvatarInstance avatar = AvatarInstance::create(asset);
    REQUIRE(avatar.isReady());

    auto overteJoints = makeOverteJointsInSameOrder(*asset);
    OverteSkeletonMapping mapping;
    std::string error;
    REQUIRE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        overteJoints,
        OverteMappingOptions{},
        mapping,
        &error));

    OvertePoseBridge bridge;
    REQUIRE(bridge.initialize(mapping, 101, &error));
    MockOverteJointSink sink(overteJoints.size());

    // Wrong thread rejected
    sink.owningThread = false;
    REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));
    REQUIRE(sink.totalCalls == 0);
    sink.owningThread = true;

    // Invalid animation input (unconfigured player or negative dt) rejected
    AnimationGraphPlayer emptyPlayer;
    REQUIRE_FALSE(bridge.stepGraphAnimation(emptyPlayer, 0.016f, avatar, sink, 1.0f, &error));
    REQUIRE_FALSE(bridge.stepGraphAnimation(emptyPlayer, -0.1f, avatar, sink, 1.0f, &error));

    // Destroyed model stops accepting pose updates or BindPose resets
    bridge.markDestroyed();
    REQUIRE(bridge.isDestroyed());
    REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));
    REQUIRE_FALSE(bridge.resetToBindPose(sink, 1.0f, &error));

    // Model switch: re-initialize bridge for a new model ID with fewer joints
    auto reducedJoints = overteJoints;
    reducedJoints.pop_back();
    OverteSkeletonMapping newMapping;
    REQUIRE(buildOverteSkeletonMapping(
        asset->deformSkeleton,
        &asset->bindPose,
        &asset->canonicalRig,
        reducedJoints,
        OverteMappingOptions{true, true},
        newMapping,
        &error));
    REQUIRE(bridge.initialize(std::move(newMapping), 202, &error));
    REQUIRE(bridge.modelInstanceId() == 202);

    // Old 15-joint sink must be rejected against the 14-joint switched model mapping
    REQUIRE_FALSE(bridge.applyPose(avatar.poseState(), sink, 1.0f, &error));

    MockOverteJointSink newSink(reducedJoints.size());
    REQUIRE(bridge.applyPose(avatar.poseState(), newSink, 1.0f, &error));
    REQUIRE(newSink.totalCalls == reducedJoints.size());
}
