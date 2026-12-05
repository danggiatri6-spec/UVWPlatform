#include "uvw/runtime/avatar/RuntimeMorphState.hpp"

#include <algorithm>
#include <cmath>

namespace uvw::runtime::avatar {

void RuntimeMorphState::initialize(const uvw::asset::AvatarAsset& asset) {
    clear();
    _morphEntries.reserve(asset.morphTargets.size());
    for (const auto& mt : asset.morphTargets) {
        auto [it, inserted] = _morphIndicesById.try_emplace(mt.morphId);
        if (inserted) {
            const std::size_t idx = _morphEntries.size();
            _morphEntries.push_back(MorphEntry{
                mt.morphId, mt.meshIndex, mt.defaultWeight,
                mt.defaultWeight, mt.minWeight, mt.maxWeight,
            });
            it->second.push_back(idx);
        } else {
            // A semantic Shape Key may be emitted once per glTF primitive/material
            // partition. One UI slider controls every mesh-bound target with that ID.
            it->second.push_back(it->second.front());
        }
    }

    for (const auto& expr : asset.expressions) {
        _expressionWeights.emplace(expr.expressionId, 0.0f);
    }
}

void RuntimeMorphState::clear() noexcept {
    _morphEntries.clear();
    _morphIndicesById.clear();
    _expressionWeights.clear();
}

void RuntimeMorphState::resetToDefaults() noexcept {
    for (auto& e : _morphEntries) {
        e.weight = e.defaultWeight;
    }
    for (auto& [id, w] : _expressionWeights) {
        (void)id;
        w = 0.0f;
    }
}

bool RuntimeMorphState::setMorphWeight(std::string_view morphId, float weight) {
    if (!std::isfinite(weight)) {
        return false;
    }
    auto it = _morphIndicesById.find(std::string(morphId));
    if (it == _morphIndicesById.end() || it->second.empty()) return false;
    auto& entry = _morphEntries[it->second.front()];
    const float clamped = std::clamp(weight, entry.minWeight, entry.maxWeight);
    entry.weight = clamped;
    return true;
}

std::optional<float> RuntimeMorphState::morphWeight(std::string_view morphId) const noexcept {
    auto it = _morphIndicesById.find(std::string(morphId));
    if (it == _morphIndicesById.end() || it->second.empty()) return std::nullopt;
    return _morphEntries[it->second.front()].weight;
}

bool RuntimeMorphState::setExpressionWeight(std::string_view expressionId, float weight) {
    if (!std::isfinite(weight)) {
        return false;
    }
    auto it = _expressionWeights.find(std::string(expressionId));
    if (it == _expressionWeights.end()) {
        return false;
    }
    it->second = std::clamp(weight, 0.0f, 1.0f);
    return true;
}

std::optional<float> RuntimeMorphState::expressionWeight(std::string_view expressionId) const noexcept {
    auto it = _expressionWeights.find(std::string(expressionId));
    if (it == _expressionWeights.end()) {
        return std::nullopt;
    }
    return it->second;
}

} // namespace uvw::runtime::avatar
