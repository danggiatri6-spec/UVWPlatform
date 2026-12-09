#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "AvatarRenderBackend.hpp"
#include <uvw/runtime/avatar/AvatarInstance.hpp>

namespace uvw::render {

enum class BridgeResult : std::uint8_t {
    Success = 0,
    InvalidInstance,
    AlreadyAttached,
    NotAttached,
    BackendFailure,
    PoseEvaluationFailure,
};

/// Connects the engine-independent Avatar Runtime to one renderer backend.
///
/// The bridge is deliberately unaware of Overte, Vulkan, SDL, or any concrete RHI.
/// One bridge is bound to one backend and is intended to be driven on the render thread.
/// The backend must outlive the bridge.
class AvatarRenderBridge {
public:
    explicit AvatarRenderBridge(IAvatarRenderBackend& backend) noexcept;
    ~AvatarRenderBridge();

    AvatarRenderBridge(const AvatarRenderBridge&) = delete;
    AvatarRenderBridge& operator=(const AvatarRenderBridge&) = delete;
    AvatarRenderBridge(AvatarRenderBridge&&) = delete;
    AvatarRenderBridge& operator=(AvatarRenderBridge&&) = delete;

    [[nodiscard]] BridgeResult attach(
        const uvw::runtime::avatar::AvatarInstance& instance,
        std::string* errorOut = nullptr);

    [[nodiscard]] BridgeResult synchronize(
        uvw::runtime::avatar::AvatarInstance& instance,
        std::string* errorOut = nullptr);

    [[nodiscard]] BridgeResult detach(
        uvw::runtime::avatar::AvatarInstanceId instanceId) noexcept;

    void detachAll() noexcept;

    [[nodiscard]] bool isAttached(
        uvw::runtime::avatar::AvatarInstanceId instanceId) const noexcept;

    [[nodiscard]] std::size_t attachedCount() const noexcept { return _handles.size(); }

private:
    [[nodiscard]] bool buildMorphWeights(
        const uvw::runtime::avatar::AvatarInstance& instance,
        std::vector<RenderMorphWeight>& outWeights) const;

    [[nodiscard]] bool buildExpressionWeights(
        const uvw::runtime::avatar::AvatarInstance& instance,
        std::vector<RenderExpressionWeight>& outWeights) const;

    IAvatarRenderBackend& _backend;
    std::unordered_map<uvw::runtime::avatar::AvatarInstanceId, RenderAvatarHandle> _handles;
    std::vector<RenderMorphWeight> _morphScratch;
    std::vector<RenderExpressionWeight> _expressionScratch;
};

} // namespace uvw::render
