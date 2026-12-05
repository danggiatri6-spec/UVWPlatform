#pragma once

#include <cstddef>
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

    bool setMorphWeight(std::string_view morphId, float weight);
    [[nodiscard]] std::optional<float> morphWeight(std::string_view morphId) const noexcept;
    [[nodiscard]] const std::vector<MorphEntry>& morphEntries() const noexcept { return _morphEntries; }

    bool setExpressionWeight(std::string_view expressionId, float weight);
    [[nodiscard]] std::optional<float> expressionWeight(std::string_view expressionId) const noexcept;

private:
    std::vector<MorphEntry> _morphEntries;
    std::unordered_map<std::string, std::vector<std::size_t>> _morphIndicesById;
    std::unordered_map<std::string, float> _expressionWeights;
};

} // namespace uvw::runtime::avatar
