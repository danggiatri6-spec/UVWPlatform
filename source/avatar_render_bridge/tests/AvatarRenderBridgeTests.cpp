#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/render/AvatarRenderBridge.hpp>

using namespace uvw::asset;
using namespace uvw::render;
using namespace uvw::runtime::avatar;

namespace {

class RecordingBackend final : public IAvatarRenderBackend {
public:
    bool createAvatar(const AvatarAsset& asset, RenderAvatarHandle& outHandle, std::string&) override {
        ++createCalls;
        lastMeshCount = asset.meshes.size();
        outHandle = nextHandle++;
        return allowCreate;
    }

    bool updatePose(RenderAvatarHandle handle, std::span<const glm::mat4> matrices, std::string&) override {
        lastHandle = handle;
        lastPoseMatrixCount = matrices.size();
        ++poseCalls;
        return allowUpdate;
    }

    bool updateMorphWeights(RenderAvatarHandle handle, std::span<const RenderMorphWeight> weights, std::string&) override {
        lastHandle = handle;
        lastMorphCount = weights.size();
        ++morphCalls;
        return allowUpdate;
    }

    bool updateExpressionWeights(RenderAvatarHandle handle, std::span<const RenderExpressionWeight> weights, std::string&) override {
        lastHandle = handle;
        lastExpressionCount = weights.size();
        ++expressionCalls;
        return allowUpdate;
    }

    void destroyAvatar(RenderAvatarHandle handle) noexcept override {
        lastDestroyedHandle = handle;
        ++destroyCalls;
    }

    RenderAvatarHandle nextHandle = 1;
    RenderAvatarHandle lastHandle = 0;
    RenderAvatarHandle lastDestroyedHandle = 0;
    std::size_t lastMeshCount = 0;
    std::size_t lastPoseMatrixCount = 0;
    std::size_t lastMorphCount = 0;
    std::size_t lastExpressionCount = 0;
    int createCalls = 0;
    int poseCalls = 0;
    int morphCalls = 0;
    int expressionCalls = 0;
    int destroyCalls = 0;
    bool allowCreate = true;
    bool allowUpdate = true;
};

std::shared_ptr<const AvatarAsset> makeStaticAvatar() {
    auto asset = std::make_shared<AvatarAsset>();
    asset->identity.avatarUuid = "uvw-render-bridge-static-test";
    asset->metadata.displayName = "Static External Avatar";

    MaterialData material;
    material.name = "Default";
    asset->materials.push_back(material);

    MeshData mesh;
    mesh.name = "Triangle";
    mesh.positions = {{0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}};
    mesh.indices = {0, 1, 2};
    mesh.submeshes = {SubmeshRange{0, 3, 0}};
    mesh.recomputeBoundingBox();
    asset->meshes.push_back(mesh);

    return asset;
}

} // namespace

TEST_CASE("Bridge attaches, synchronizes, and detaches a static external Avatar") {
    RecordingBackend backend;
    AvatarRenderBridge bridge(backend);
    auto instance = AvatarInstance::create(makeStaticAvatar());

    REQUIRE(instance.isReady());
    REQUIRE(bridge.attach(instance) == BridgeResult::Success);
    REQUIRE(bridge.isAttached(instance.id()));
    REQUIRE(bridge.attachedCount() == 1);
    REQUIRE(backend.createCalls == 1);
    REQUIRE(backend.lastMeshCount == 1);

    REQUIRE(bridge.synchronize(instance) == BridgeResult::Success);
    REQUIRE(backend.poseCalls == 1);
    REQUIRE(backend.lastPoseMatrixCount == 0); // Static external asset has no skeleton.
    REQUIRE(backend.morphCalls == 1);
    REQUIRE(backend.lastMorphCount == 0);
    REQUIRE(backend.expressionCalls == 1);
    REQUIRE(backend.lastExpressionCount == 0);

    REQUIRE(bridge.detach(instance.id()) == BridgeResult::Success);
    REQUIRE_FALSE(bridge.isAttached(instance.id()));
    REQUIRE(bridge.attachedCount() == 0);
    REQUIRE(backend.destroyCalls == 1);
}

TEST_CASE("Bridge rejects duplicate attachment and missing handles") {
    RecordingBackend backend;
    AvatarRenderBridge bridge(backend);
    auto instance = AvatarInstance::create(makeStaticAvatar());

    REQUIRE(bridge.synchronize(instance) == BridgeResult::NotAttached);
    REQUIRE(bridge.attach(instance) == BridgeResult::Success);
    REQUIRE(bridge.attach(instance) == BridgeResult::AlreadyAttached);
    REQUIRE(backend.createCalls == 1);
}

TEST_CASE("Bridge releases backend resources when destroyed") {
    RecordingBackend backend;
    {
        AvatarRenderBridge bridge(backend);
        auto instance = AvatarInstance::create(makeStaticAvatar());
        REQUIRE(bridge.attach(instance) == BridgeResult::Success);
    }
    REQUIRE(backend.destroyCalls == 1);
}

TEST_CASE("Bridge reports backend creation failures") {
    RecordingBackend backend;
    backend.allowCreate = false;
    AvatarRenderBridge bridge(backend);
    auto instance = AvatarInstance::create(makeStaticAvatar());
    std::string error;

    REQUIRE(bridge.attach(instance, &error) == BridgeResult::BackendFailure);
    REQUIRE_FALSE(error.empty());
    REQUIRE(bridge.attachedCount() == 0);
}

} // namespace
