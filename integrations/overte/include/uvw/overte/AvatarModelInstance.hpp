#pragma once

#include <memory>
#include <string>
#include <vector>

#include <Model.h>
#include <ModelCache.h>
#include <render/Scene.h>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/overte/OvertePoseBridge.hpp>
#include <uvw/runtime/avatar/AnimationGraphPlayer.hpp>
#include <uvw/runtime/avatar/AnimationPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>
#include <uvw/runtime/avatar/RuntimePoseState.hpp>

namespace uvw::overte {

/// Owns one Overte Model and, while attached, the Scene that contains its render items.
/// Call removeFromScene() on the Model's owning thread before releasing the instance.
class AvatarModelInstance final {
public:
    AvatarModelInstance(
        ModelPointer model,
        OverteSkeletonMapping mapping);
    ~AvatarModelInstance();

    AvatarModelInstance(const AvatarModelInstance&) = delete;
    AvatarModelInstance& operator=(const AvatarModelInstance&) = delete;

    [[nodiscard]] const ModelPointer& model() const noexcept { return _model; }
    [[nodiscard]] bool isInScene() const noexcept { return static_cast<bool>(_scene); }
    [[nodiscard]] bool isDestroyed() const noexcept { return _bridge.isDestroyed(); }
    [[nodiscard]] const OvertePoseBridge& poseBridge() const noexcept { return _bridge; }

    /// Adds the model's render items and submits the transaction to the supplied Scene.
    [[nodiscard]] bool addToScene(const render::ScenePointer& scene, std::string* errorOut = nullptr);

    /// Removes the model's render items and submits the transaction to its current Scene.
    [[nodiscard]] bool removeFromScene(std::string* errorOut = nullptr);

    /// Marks the instance destroyed and detaches from the Scene if still attached.
    [[nodiscard]] bool destroy(std::string* errorOut = nullptr);

    /// Applies UVW local joint transforms to Overte Rig on the Model owning thread.
    /// Runtime joint scale changes are rejected because Model::setJointState accepts only rotation/translation.
    [[nodiscard]] bool applyPose(
        const uvw::runtime::avatar::RuntimePoseState& pose,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    /// Restores the avatar's BindPose in Overte Rig on the Model owning thread.
    [[nodiscard]] bool resetToBindPose(
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    [[nodiscard]] bool stepGraphAnimation(
        uvw::runtime::avatar::AnimationGraphPlayer& player,
        float deltaSeconds,
        uvw::runtime::avatar::AvatarInstance& avatar,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    [[nodiscard]] bool stopGraphAnimation(
        uvw::runtime::avatar::AnimationGraphPlayer& player,
        uvw::runtime::avatar::AvatarInstance& avatar,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    [[nodiscard]] bool stepClipAnimation(
        uvw::runtime::avatar::AnimationPlayer& player,
        float deltaSeconds,
        uvw::runtime::avatar::AvatarInstance& avatar,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

    [[nodiscard]] bool stopClipAnimation(
        uvw::runtime::avatar::AnimationPlayer& player,
        uvw::runtime::avatar::AvatarInstance& avatar,
        float priority = 1.0f,
        std::string* errorOut = nullptr);

private:
    ModelPointer _model;
    render::ScenePointer _scene;
    OvertePoseBridge _bridge;
};

struct AvatarModelInstanceResult {
    std::shared_ptr<AvatarModelInstance> instance;
    std::vector<std::string> warnings;
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept {
        return static_cast<bool>(instance) && error.empty();
    }
};

/// Builds and installs a static/bind-pose AvatarAsset into a fresh Overte Model.
/// The caller controls when the returned instance is added to a Scene.
[[nodiscard]] AvatarModelInstanceResult createAvatarModelInstance(
    ModelCache& modelCache,
    const uvw::asset::AvatarAsset& asset);

} // namespace uvw::overte
