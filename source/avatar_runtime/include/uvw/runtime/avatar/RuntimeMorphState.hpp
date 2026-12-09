#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <uvw/asset/AvatarAsset.hpp>

namespace uvw::runtime::avatar {

/// Per-instance mutable Morph Target & LogicalExpression weights (no vertex blending here).
class RuntimeMorphState {
public:
    struct MorphEntry {
        std::string morphId;
        std::uint32_t meshIndex = 0;
        float weight = 0.0f;
        float defaultWeight = 0.0f;
        float minWeight = 0.0f;
        float maxWeight = 1.0f;
    };

    void initialize(const uvw::asset::AvatarAsset& asset);
    void clear() noexcept;

    void resetToDefaults() noexcept;
    /// Monotonic state revision used by per-instance evaluation caches.
    [[nodiscard]] std::uint64_t revision() const noexcept { return _revision; }

    bool setMorphWeight(std::string_view morphId, float weight);
    [[nodiscard]] std::optional<float> morphWeight(std::string_view morphId) const noexcept;
    [[nodiscard]] const std::vector<MorphEntry>& morphEntries() const noexcept { return _morphEntries; }

    bool setExpressionWeight(std::string_view expressionId, float weight);
    [[nodiscard]] std::optional<float> expressionWeight(std::string_view expressionId) const noexcept;

private:
    void touch() noexcept;

    std::uint64_t _revision = 1;
    std::vector<MorphEntry> _morphEntries;
    std::unordered_map<std::string, std::size_t> _morphIndexById;
    std::unordered_map<std::string, float> _expressionWeights;
};

} // namespace uvw::runtime::avatar
