#pragma once

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <string>

#include <uvw/asset/AvatarAsset.hpp>

#include "AvatarInstanceId.hpp"
#include "AvatarRuntimeCapabilities.hpp"
#include "AvatarSaveData.hpp"
#include "ClothingFitEvaluator.hpp"
#include "RuntimeAppearanceState.hpp"
#include "RuntimeMorphEvaluator.hpp"
#include "RuntimeMeshDeformer.hpp"
#include "RuntimeMorphState.hpp"
#include "RuntimePoseState.hpp"

namespace uvw::runtime::avatar {

enum class InstanceLifecycleState : std::uint8_t {
    Uninitialized = 0,
    Ready,
    Invalid,
    Destroyed,
};

/**
 * Isolated mutable runtime instance created from a shared read-only AvatarAsset.
 * Non-copyable to guarantee unique AvatarInstanceId identity; movable with moved-from reset.
 */
class AvatarInstance {
public:
    AvatarInstance() = default;
    AvatarInstance(const AvatarInstance&) = delete;
    AvatarInstance& operator=(const AvatarInstance&) = delete;
    AvatarInstance(AvatarInstance&& other) noexcept;
    AvatarInstance& operator=(AvatarInstance&& other) noexcept;
    ~AvatarInstance() = default;

    [[nodiscard]] static AvatarInstance create(
        std::shared_ptr<const uvw::asset::AvatarAsset> asset,
        std::string* errorOut = nullptr,
        AvatarInstanceId explicitId = kInvalidAvatarInstanceId);

    void destroy() noexcept;

    [[nodiscard]] AvatarInstanceId id() const noexcept { return _id; }
    [[nodiscard]] InstanceLifecycleState lifecycleState() const noexcept { return _state; }
    [[nodiscard]] bool isReady() const noexcept { return _state == InstanceLifecycleState::Ready; }
    [[nodiscard]] bool hasValidAsset() const noexcept { return _asset != nullptr && isReady(); }

    [[nodiscard]] std::shared_ptr<const uvw::asset::AvatarAsset> asset() const noexcept { return _asset; }
    [[nodiscard]] const AvatarRuntimeCapabilities& capabilities() const noexcept { return _capabilities; }
    [[nodiscard]] const AvatarCapabilities& avatarCapabilities() const noexcept { return _capabilities.avatar; }
    [[nodiscard]] uvw::asset::AvatarOrigin origin() const noexcept { return _capabilities.origin; }

    [[nodiscard]] bool canShowBodyMorphUI() const noexcept { return isReady() && _capabilities.canShowBodyMorphUI(); }
    [[nodiscard]] bool canShowFaceMorphUI() const noexcept { return isReady() && _capabilities.canShowFaceMorphUI(); }
    [[nodiscard]] bool canShowMuscleMorphUI() const noexcept { return isReady() && _capabilities.canShowMuscleMorphUI(); }
    [[nodiscard]] bool canShowExpressionUI() const noexcept { return isReady() && _capabilities.canShowExpressionUI(); }
    [[nodiscard]] bool canShowGenericMorphUI() const noexcept { return isReady() && _capabilities.canShowGenericMorphUI(); }
    [[nodiscard]] bool canUseAnimation() const noexcept { return isReady() && _capabilities.canUseAnimation(); }

    [[nodiscard]] AvatarSaveData exportSaveData() const;
    bool applySaveData(const AvatarSaveData& saveData, std::string* errorOut = nullptr);

    [[nodiscard]] bool evaluateMorphDeltas(std::size_t meshIndex, MeshMorphDeltaBuffer& outDeltas) const;
    /// Evaluates current morph deltas and the latest evaluated pose into CPU-deformed mesh buffers.
    [[nodiscard]] bool evaluateDeformedMesh(std::size_t meshIndex, DeformedMeshBuffers& outBuffers) const;
    [[nodiscard]] bool evaluateClothingPositions(
        std::string_view itemId,
        std::size_t fitIndex,
        std::vector<glm::vec3>& outPositions) const;
    /// Refit a garment to the current body Morph state, then apply the garment's own skinning.
    [[nodiscard]] bool evaluateClothingDeformedMesh(
        std::string_view itemId,
        std::size_t fitIndex,
        DeformedMeshBuffers& outBuffers) const;

    [[nodiscard]] RuntimePoseState& poseState() noexcept { return _poseState; }
    [[nodiscard]] const RuntimePoseState& poseState() const noexcept { return _poseState; }

    [[nodiscard]] RuntimeMorphState& morphState() noexcept { return _morphState; }
    [[nodiscard]] const RuntimeMorphState& morphState() const noexcept { return _morphState; }

    [[nodiscard]] RuntimeAppearanceState& appearanceState() noexcept { return _appearanceState; }
    [[nodiscard]] const RuntimeAppearanceState& appearanceState() const noexcept { return _appearanceState; }

private:
    struct CachedMorphDeltas {
        std::uint64_t stateRevision = 0;
        MeshMorphDeltaBuffer deltas;
    };

    AvatarInstanceId _id = kInvalidAvatarInstanceId;
    InstanceLifecycleState _state = InstanceLifecycleState::Uninitialized;
    std::shared_ptr<const uvw::asset::AvatarAsset> _asset;
    AvatarRuntimeCapabilities _capabilities;
    RuntimePoseState _poseState;
    RuntimeMorphState _morphState;
    RuntimeAppearanceState _appearanceState;
    // Instance-local cache; entries are valid only for the current morph-state revision.
    mutable std::unordered_map<std::size_t, CachedMorphDeltas> _morphDeltaCache;
};

} // namespace uvw::runtime::avatar
