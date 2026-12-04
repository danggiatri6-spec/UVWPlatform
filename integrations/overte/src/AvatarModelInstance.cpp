#include <uvw/overte/AvatarModelInstance.hpp>

#include <QThread>

#include <utility>

#include <uvw/overte/AvatarAssetToHFM.hpp>

namespace uvw::overte {
namespace {

void setError(std::string* errorOut, const char* message) {
    if (errorOut) {
        *errorOut = message;
    }
}

} // namespace

AvatarModelInstance::AvatarModelInstance(ModelPointer model) : _model(std::move(model)) {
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

    result.instance = std::make_shared<AvatarModelInstance>(std::move(model));
    return result;
}

} // namespace uvw::overte
