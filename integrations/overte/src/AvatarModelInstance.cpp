#include <uvw/overte/AvatarModelInstance.hpp>

#include <QThread>

#include <atomic>
#include <string>
#include <utility>
#include <vector>

#include <uvw/overte/AvatarAssetToHFM.hpp>

namespace uvw::overte {
namespace {

std::atomic<std::uint64_t> gNextModelInstanceId{1};

void setError(std::string* errorOut, const char* message) {
    if (errorOut) {
        *errorOut = message;
    }
}

class OverteModelJointSink final : public IOverteJointStateSink {
public:
    explicit OverteModelJointSink(const ModelPointer& model)
        : _model(model) {
    }

    [[nodiscard]] bool isLoaded() const noexcept override {
        return _model && _model->isLoaded();
    }

    [[nodiscard]] bool isRenderable() const noexcept override {
        return _model && _model->isRenderable();
    }

    [[nodiscard]] bool isOwningThread() const noexcept override {
        return _model && QThread::currentThread() == _model->thread();
    }

    [[nodiscard]] std::size_t modelJointCount() const noexcept override {
        return isLoaded()
            ? static_cast<std::size_t>(_model->getHFMModel().joints.size())
            : 0;
    }

    void setJointState(
        int index,
        bool valid,
        const glm::quat& rotation,
        const glm::vec3& translation,
        float priority) override {
        if (_model) {
            _model->setJointState(index, valid, rotation, translation, priority);
        }
    }

    void clearJointState(int index) override {
        if (_model) {
            _model->clearJointState(index);
        }
    }

private:
    const ModelPointer& _model;
};

} // namespace

AvatarModelInstance::AvatarModelInstance(
    ModelPointer model,
    OverteSkeletonMapping mapping)
    : _model(std::move(model)) {
    std::string initError;
    if (mapping.isValid()) {
        const auto id = gNextModelInstanceId.fetch_add(1, std::memory_order_relaxed);
        (void)_bridge.initialize(std::move(mapping), id, &initError);
    }
}

AvatarModelInstance::~AvatarModelInstance() {
    _bridge.markDestroyed();
}

bool AvatarModelInstance::addToScene(
    const render::ScenePointer& scene,
    std::string* errorOut) {

    if (_bridge.isDestroyed()) {
        setError(errorOut, "AvatarModelInstance has been destroyed.");
        return false;
    }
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
    // Do not require isRenderable() before the first add. In the pinned
    // Overte Model implementation, mesh state is initialized by updateGeometry(),
    // which Model::addToScene() invokes itself. Requiring isRenderable() here
    // would reject a fresh model before that initialization can happen.
    if (!_model->isLoaded()) {
        setError(errorOut, "Avatar Model Geometry is not loaded.");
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

bool AvatarModelInstance::destroy(std::string* errorOut) {
    if (_scene) {
        if (!removeFromScene(errorOut)) {
            return false;
        }
    }
    _bridge.markDestroyed();
    _model.reset();
    return true;
}

bool AvatarModelInstance::applyPose(
    const uvw::runtime::avatar::RuntimePoseState& pose,
    float priority,
    std::string* errorOut) {

    OverteModelJointSink sink(_model);
    return _bridge.applyPose(pose, sink, priority, errorOut);
}

bool AvatarModelInstance::resetToBindPose(
    float priority,
    std::string* errorOut) {

    OverteModelJointSink sink(_model);
    return _bridge.resetToBindPose(sink, priority, errorOut);
}

bool AvatarModelInstance::stepGraphAnimation(
    uvw::runtime::avatar::AnimationGraphPlayer& player,
    float deltaSeconds,
    uvw::runtime::avatar::AvatarInstance& avatar,
    float priority,
    std::string* errorOut) {

    OverteModelJointSink sink(_model);
    return _bridge.stepGraphAnimation(player, deltaSeconds, avatar, sink, priority, errorOut);
}

bool AvatarModelInstance::stopGraphAnimation(
    uvw::runtime::avatar::AnimationGraphPlayer& player,
    uvw::runtime::avatar::AvatarInstance& avatar,
    float priority,
    std::string* errorOut) {

    OverteModelJointSink sink(_model);
    return _bridge.stopGraphAnimation(player, avatar, sink, priority, errorOut);
}

bool AvatarModelInstance::stepClipAnimation(
    uvw::runtime::avatar::AnimationPlayer& player,
    float deltaSeconds,
    uvw::runtime::avatar::AvatarInstance& avatar,
    float priority,
    std::string* errorOut) {

    OverteModelJointSink sink(_model);
    return _bridge.stepClipAnimation(player, deltaSeconds, avatar, sink, priority, errorOut);
}

bool AvatarModelInstance::stopClipAnimation(
    uvw::runtime::avatar::AnimationPlayer& player,
    uvw::runtime::avatar::AvatarInstance& avatar,
    float priority,
    std::string* errorOut) {

    OverteModelJointSink sink(_model);
    return _bridge.stopClipAnimation(player, avatar, sink, priority, errorOut);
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

    OverteSkeletonMapping mapping;
    if (!asset.deformSkeleton.isEmpty()) {
        const auto& hfmJoints = model->getHFMModel().joints;
        std::vector<OverteJointDescriptor> targetJoints;
        targetJoints.reserve(static_cast<std::size_t>(hfmJoints.size()));
        for (const auto& hfmJoint : hfmJoints) {
            targetJoints.push_back(OverteJointDescriptor{
                hfmJoint.name.toStdString(),
                hfmJoint.parentIndex
            });
        }

        std::string mapError;
        OverteMappingOptions options;
        options.allowMissingTargetJoints = false;
        options.requireMatchingParentTopology = true;
        if (!buildOverteSkeletonMapping(
                asset.deformSkeleton,
                &asset.bindPose,
                &asset.canonicalRig,
                targetJoints,
                options,
                mapping,
                &mapError)) {
            result.error = std::move(mapError);
            return result;
        }
        result.warnings.insert(
            result.warnings.end(),
            mapping.warnings.begin(),
            mapping.warnings.end());
    }

    result.instance = std::make_shared<AvatarModelInstance>(
        std::move(model),
        std::move(mapping));
    return result;
}

} // namespace uvw::overte
