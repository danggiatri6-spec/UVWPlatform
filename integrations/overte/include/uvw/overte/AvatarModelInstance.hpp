#pragma once

#include <memory>
#include <string>
#include <vector>

#include <Model.h>
#include <ModelCache.h>
#include <render/Scene.h>

#include <uvw/asset/AvatarAsset.hpp>
#include <uvw/avatar/SkeletonDefinition.hpp>
#include <uvw/runtime/avatar/RuntimePoseState.hpp>

namespace uvw::runtime::avatar {
class AnimationPlayer;
class AvatarInstance;
}

namespace uvw::overte {

/// Owns one Overte Model and, while attached, the Scene that contains its render items.
/// Call removeFromScene() on the Model's owning thread before releasing the instance.
class AvatarModelInstance final {
public:
    AvatarModelInstance(
        ModelPointer model,
        uvw::avatar::SkeletonDefinition deformSkeleton,
        std::vector<std::string> morphChannelIds);

    [[nodiscard]] const ModelPointer& model() const noexcept { return _model; }
    [[nodiscard]] bool isInScene() const noexcept { return static_cast<bool>(_scene); }

    /// Adds the model's render items and submits the transaction to the supplied Scene.
    [[nodiscard]] bool addToScene(const render::ScenePointer& scene, std::string* errorOut = nullptr);

    /// Removes the model's render items and submits the transaction to its current Scene.
    [[nodiscard]] bool removeFromScene(std::string* errorOut = nullptr);

    /// Applies UVW local joint transforms to Overte Rig on the Model owning thread.
    /// Runtime joint scale changes are rejected because Model::setJointState accepts only rotation/translation.
    [[nodiscard]] bool applyPose(
        const uvw::runtime::avatar::RuntimePoseState& pose,
        std::string* errorOut = nullptr);

    /// Applies per-instance Morph weights and logical expressions to Overte blendshape channels.
    [[nodiscard]] bool applyMorphs(
        const uvw::runtime::avatar::AvatarInstance& avatar,
        std::string* errorOut = nullptr);

    /// Advances an existing UVW AnimationPlayer, evaluates the AvatarInstance pose,
    /// then forwards the sampled local transforms and Morph weights to Overte.
    [[nodiscard]] bool updateAnimation(
        uvw::runtime::avatar::AnimationPlayer& player,
        float deltaSeconds,
        uvw::runtime::avatar::AvatarInstance& avatar,
        std::string* errorOut = nullptr);

private:
    ModelPointer _model;
    render::ScenePointer _scene;
    uvw::avatar::SkeletonDefinition _deformSkeleton;
    std::vector<glm::vec3> _jointBindScales;
    std::vector<std::string> _morphChannelIds;
    std::vector<glm::quat> _lastAppliedRotations;
    std::vector<glm::vec3> _lastAppliedTranslations;
    bool _hasAppliedPose = false;
};

struct AvatarModelInstanceResult {
    std::shared_ptr<AvatarModelInstance> instance;
    std::vector<std::string> warnings;
    std::string error;

    [[nodiscard]] bool succeeded() const noexcept {
        return static_cast<bool>(instance) && error.empty();
    }
};

/// Builds and installs an AvatarAsset into a fresh Overte Model, initially in bind pose.
/// The caller controls when the returned instance is added to a Scene.
[[nodiscard]] AvatarModelInstanceResult createAvatarModelInstance(
    ModelCache& modelCache,
    const uvw::asset::AvatarAsset& asset);

} // namespace uvw::overte
