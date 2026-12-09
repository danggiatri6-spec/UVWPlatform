#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <glm/mat4x4.hpp>

#include <uvw/asset/AvatarAsset.hpp>

namespace uvw::render {

using RenderAvatarHandle = std::uint64_t;
inline constexpr RenderAvatarHandle kInvalidRenderAvatarHandle = 0;

/// Runtime feature gates derived from AvatarAsset by Avatar Runtime.
struct RenderAvatarCapabilities {
    bool bodyMorphSliders = false;
    bool faceMorphSliders = false;
    bool muscleMorphSliders = false;
    bool nativeSkeleton = false;
    bool animationRetargeting = false;
    bool expressionControls = false;
};

/// A resolved per-instance morph weight. Morph geometry remains immutable in AvatarAsset.
struct RenderMorphWeight {
    std::string morphId;
    std::uint32_t meshIndex = 0;
    float weight = 0.0f;
};

/// Logical expression control (e.g. smile, blink_left) before its asset-defined bindings.
struct RenderExpressionWeight {
    std::string expressionId;
    float weight = 0.0f;
};

/// Engine-specific implementation boundary. Implementations own all GPU/renderer resources.
///
/// Contract:
/// - createAvatar must synchronously copy or upload all data it needs from AvatarAsset;
///   it must not retain references or pointers into the caller's AvatarAsset.
/// - capabilities are computed by Avatar Runtime and must be respected for morph/animation features.
/// - updatePose receives skin matrices in deform-skeleton joint order.
/// - updateMorphWeights receives direct morph weights; immutable target deltas remain in AvatarAsset.
/// - updateExpressionWeights receives logical expression weights. The backend resolves these
///   through AvatarAsset::expressions and combines them with direct morph weights.
/// - All methods are called on the render thread unless a backend explicitly documents otherwise.
/// - destroyAvatar must be safe for a valid handle and must not throw.
class IAvatarRenderBackend {
public:
    virtual ~IAvatarRenderBackend() = default;

    [[nodiscard]] virtual bool createAvatar(
        const uvw::asset::AvatarAsset& asset,
        const RenderAvatarCapabilities& capabilities,
        RenderAvatarHandle& outHandle,
        std::string& errorOut) = 0;

    [[nodiscard]] virtual bool updatePose(
        RenderAvatarHandle handle,
        std::span<const glm::mat4> skinMatrices,
        std::string& errorOut) = 0;

    [[nodiscard]] virtual bool updateMorphWeights(
        RenderAvatarHandle handle,
        std::span<const RenderMorphWeight> weights,
        std::string& errorOut) = 0;

    [[nodiscard]] virtual bool updateExpressionWeights(
        RenderAvatarHandle handle,
        std::span<const RenderExpressionWeight> weights,
        std::string& errorOut) = 0;

    virtual void destroyAvatar(RenderAvatarHandle handle) noexcept = 0;
};

} // namespace uvw::render
