#include <uvw/overte/AvatarModelInstance.hpp>

#include <QThread>

#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <uvw/overte/AvatarAssetToHFM.hpp>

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
    std::vector<glm::vec3> jointBindScales)
    : _model(std::move(model)),
      _jointBindScales(std::move(jointBindScales)) {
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
    float priority,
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
    if (!std::isfinite(priority)) {
        setError(errorOut, "Pose priority must be finite.");
        return false;
    }

    const std::size_t modelJointCount = static_cast<std::size_t>(_model->getHFMModel().joints.size());
    if (_jointBindScales.empty() ||
        pose.jointCount() != _jointBindScales.size() ||
        modelJointCount != _jointBindScales.size()) {
        setError(errorOut, "RuntimePoseState joint count does not match the installed HFM skeleton.");
        return false;
    }

    struct JointUpdate {
        glm::quat rotation;
        glm::vec3 translation;
    };
    std::vector<JointUpdate> updates;
    updates.reserve(pose.jointCount());

    constexpr float kScaleTolerance = 1.0e-4f;
    for (std::size_t i = 0; i < pose.jointCount(); ++i) {
        const auto& transform = pose.poseBuffer().localTransform(static_cast<uvw::avatar::JointIndex>(i));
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
        updates.push_back({
            glm::normalize(transform.rotation),
            transform.translation
        });
    }

    for (std::size_t i = 0; i < updates.size(); ++i) {
        _model->setJointState(
            static_cast<int>(i),
            true,
            updates[i].rotation,
            updates[i].translation,
            priority);
    }
    return true;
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

    std::vector<glm::vec3> jointBindScales;
    if (!asset.deformSkeleton.isEmpty()) {
        jointBindScales.reserve(asset.deformSkeleton.jointCount());
        for (const auto& joint : asset.deformSkeleton.joints()) {
            jointBindScales.push_back(joint.localBindTransform.scale);
        }
    }
    result.instance = std::make_shared<AvatarModelInstance>(
        std::move(model),
        std::move(jointBindScales));
    return result;
}

} // namespace uvw::overte
