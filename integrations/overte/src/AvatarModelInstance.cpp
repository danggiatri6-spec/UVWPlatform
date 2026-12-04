#include <uvw/overte/AvatarModelInstance.hpp>

#include <QThread>

#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <uvw/overte/AvatarAssetToHFM.hpp>
#include <uvw/runtime/avatar/AnimationPlayer.hpp>
#include <uvw/runtime/avatar/AvatarInstance.hpp>

namespace uvw::overte {
namespace {

void setError(std::string* errorOut, const char* message) {
    if (errorOut) {
        *errorOut = message;
    }
}

bool finite(const glm::vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool finite(const glm::quat& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) &&
           std::isfinite(value.z) && std::isfinite(value.w);
}

} // namespace

AvatarModelInstance::AvatarModelInstance(
    ModelPointer model,
    uvw::avatar::SkeletonDefinition deformSkeleton)
    : _model(std::move(model)),
      _deformSkeleton(std::move(deformSkeleton)) {
    _jointBindScales.reserve(_deformSkeleton.jointCount());
    for (const auto& joint : _deformSkeleton.joints()) {
        _jointBindScales.push_back(joint.localBindTransform.scale);
    }
}

bool AvatarModelInstance::addToScene(
    const render::ScenePointer& scene,
    std::string* errorOut) {

    if (!_model) {
        setError(errorOut, "AvatarModelInstance has no Model.");
        return false;
    }
    if (!scene) {
        setError(errorOut, "Cannot add an Avatar Model to a null Scene.");
        return false;
    }
    if (QThread::currentThread() != _model->thread()) {
        setError(errorOut, "Model::addToScene must run on the Model owning thread.");
        return false;
    }
    if (_scene) {
        if (_scene == scene) {
            return true;
        }
        setError(errorOut, "Avatar Model is already attached to a different Scene.");
        return false;
    }
    if (!_model->isLoaded() || !_model->isRenderable()) {
        setError(errorOut, "Avatar Model Geometry is not loaded or renderable.");
        return false;
    }

    render::Transaction transaction;
    if (!_model->addToScene(scene, transaction)) {
        setError(errorOut, "Overte Model::addToScene rejected the Avatar Model.");
        return false;
    }

    scene->enqueueTransaction(transaction);
    _scene = scene;
    return true;
}

bool AvatarModelInstance::removeFromScene(std::string* errorOut) {
    if (!_model) {
        setError(errorOut, "AvatarModelInstance has no Model.");
        return false;
    }
    if (QThread::currentThread() != _model->thread()) {
        setError(errorOut, "Model::removeFromScene must run on the Model owning thread.");
        return false;
    }
    if (!_scene) {
        return true;
    }

    render::Transaction transaction;
    if (_model->isAddedToScene()) {
        _model->removeFromScene(_scene, transaction);
        _scene->enqueueTransaction(transaction);
    }
    _scene.reset();
    return true;
}

bool AvatarModelInstance::applyPose(
    const uvw::runtime::avatar::RuntimePoseState& pose,
    std::string* errorOut) {

    if (!_model || !_model->isLoaded() || !_model->isRenderable()) {
        setError(errorOut, "Avatar Model is not loaded and renderable.");
        return false;
    }
    if (QThread::currentThread() != _model->thread()) {
        setError(errorOut, "Model::setJointState must run on the Model owning thread.");
        return false;
    }
    if (!pose.isInitialized()) {
        setError(errorOut, "RuntimePoseState is not initialized.");
        return false;
    }
    const std::size_t modelJointCount = static_cast<std::size_t>(_model->getHFMModel().joints.size());
    if (_deformSkeleton.isEmpty() ||
        !pose.matchesSkeleton(_deformSkeleton) ||
        pose.jointCount() != _jointBindScales.size() ||
        modelJointCount != _jointBindScales.size()) {
        setError(errorOut, "RuntimePoseState skeleton identity/order does not match the installed HFM skeleton.");
        return false;
    }

    constexpr float kScaleTolerance = 1.0e-4f;
    for (std::size_t i = 0; i < pose.jointCount(); ++i) {
        const auto& transform = pose.localTransform(static_cast<uvw::avatar::JointIndex>(i));
        if (!finite(transform.translation) || !finite(transform.rotation) || !finite(transform.scale)) {
            setError(errorOut, "RuntimePoseState contains a non-finite local transform.");
            return false;
        }
        const float rotationLength = glm::length(transform.rotation);
        if (!std::isfinite(rotationLength) || rotationLength < 1.0e-6f) {
            setError(errorOut, "RuntimePoseState contains a zero-length joint rotation.");
            return false;
        }
        if (glm::length(transform.scale - _jointBindScales[i]) > kScaleTolerance) {
            setError(errorOut, "Runtime joint scale changes are not supported by Overte Model::setJointState.");
            return false;
        }
    }

    if (_lastAppliedRotations.size() != pose.jointCount() ||
        _lastAppliedTranslations.size() != pose.jointCount()) {
        _lastAppliedRotations.assign(pose.jointCount(), glm::quat(1.0f, 0.0f, 0.0f, 0.0f));
        _lastAppliedTranslations.assign(pose.jointCount(), glm::vec3(0.0f));
        _hasAppliedPose = false;
    }

    constexpr float kRotationDotThreshold = 0.9999999f;
    constexpr float kTranslationTolerance = 1.0e-5f;
    for (std::size_t i = 0; i < pose.jointCount(); ++i) {
        const auto& transform = pose.localTransform(static_cast<uvw::avatar::JointIndex>(i));
        const glm::quat rotation = glm::normalize(transform.rotation);
        const glm::vec3 translation = transform.translation;
        const bool changed = !_hasAppliedPose ||
            std::abs(glm::dot(rotation, _lastAppliedRotations[i])) < kRotationDotThreshold ||
            glm::length(translation - _lastAppliedTranslations[i]) > kTranslationTolerance;
        if (changed) {
            _model->setJointState(
                static_cast<int>(i),
                true,
                rotation,
                translation,
                1.0f);
            _lastAppliedRotations[i] = rotation;
            _lastAppliedTranslations[i] = translation;
        }
    }
    _hasAppliedPose = true;
    return true;
}

bool AvatarModelInstance::updateAnimation(
    uvw::runtime::avatar::AnimationPlayer& player,
    float deltaSeconds,
    uvw::runtime::avatar::AvatarInstance& avatar,
    std::string* errorOut) {

    if (!_model || QThread::currentThread() != _model->thread()) {
        setError(errorOut, "Animation update must run on the Model owning thread.");
        return false;
    }
    if (!_model->isLoaded() || !_model->isRenderable()) {
        setError(errorOut, "Overte Model is not loaded and renderable for animation.");
        return false;
    }
    if (!avatar.isReady() || !avatar.poseState().isInitialized()) {
        setError(errorOut, "UVW AvatarInstance is not ready for animation.");
        return false;
    }
    if (!avatar.poseState().matchesSkeleton(_deformSkeleton)) {
        setError(errorOut, "UVW AvatarInstance skeleton does not match the installed Overte Model.");
        return false;
    }
    if (!player.update(deltaSeconds, avatar)) {
        setError(errorOut, "AnimationPlayer could not evaluate the requested AvatarInstance pose.");
        return false;
    }
    return applyPose(avatar.poseState(), errorOut);
}

AvatarModelInstanceResult createAvatarModelInstance(
    ModelCache& modelCache,
    const uvw::asset::AvatarAsset& asset) {

    AvatarModelInstanceResult result;
    if (QThread::currentThread() != modelCache.thread()) {
        result.error = "Avatar Model creation must run on the ModelCache owning thread.";
        return result;
    }

    ProcessedAvatarHfm processed = buildProcessedAvatarHfm(asset);
    result.warnings = std::move(processed.warnings);
    if (!processed.succeeded()) {
        result.error = processed.error.empty()
            ? "AvatarAsset to HFM conversion failed."
            : std::move(processed.error);
        return result;
    }

    Geometry::Pointer geometry = modelCache.createGeometryFromProcessedHFMModel(
        processed.model,
        processed.materialMapping);
    if (!geometry) {
        result.error = "ModelCache failed to create Geometry from the processed HFM model.";
        return result;
    }

    auto model = std::make_shared<Model>();
    if (QThread::currentThread() != model->thread()) {
        result.error = "New Model was created on an unexpected thread.";
        return result;
    }
    if (!model->setGeometryFromMemory(geometry)) {
        result.error = "Model::setGeometryFromMemory rejected the prepared Geometry.";
        return result;
    }

    result.instance = std::make_shared<AvatarModelInstance>(
        std::move(model),
        asset.deformSkeleton);
    return result;
}

} // namespace uvw::overte
