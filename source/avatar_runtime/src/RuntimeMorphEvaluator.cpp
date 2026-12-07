#include "uvw/runtime/avatar/RuntimeMorphEvaluator.hpp"

#include <algorithm>
#include <unordered_map>

namespace uvw::runtime::avatar {

namespace {

bool isMorphCategoryAllowed(uvw::asset::MorphCategory cat, const AvatarCapabilities& caps) noexcept {
    switch (cat) {
    case uvw::asset::MorphCategory::Body:
        return caps.bodyMorphSliders;
    case uvw::asset::MorphCategory::Face:
        return caps.faceMorphSliders;
    case uvw::asset::MorphCategory::Muscle:
        return caps.muscleMorphSliders;
    case uvw::asset::MorphCategory::Expression:
    case uvw::asset::MorphCategory::Custom:
        return caps.expressionControls;
    }
    return false;
}

} // namespace

bool RuntimeMorphEvaluator::evaluateMeshDeltas(
    const uvw::asset::AvatarAsset& asset,
    const RuntimeMorphState& morphState,
    const AvatarCapabilities& capabilities,
    std::size_t meshIndex,
    MeshMorphDeltaBuffer& outDeltas) {
    if (meshIndex >= asset.meshes.size()) {
        return false;
    }

    const std::size_t vCount = asset.meshes[meshIndex].vertexCount();
    outDeltas.resize(vCount);

    std::unordered_map<std::string, float> effectiveWeights;
    std::unordered_map<std::string, uvw::asset::MorphCategory> morphCategories;
    morphCategories.reserve(asset.morphTargets.size());
    for (const auto& mt : asset.morphTargets) {
        morphCategories.try_emplace(mt.morphId, mt.category);
        if (mt.meshIndex != meshIndex || !isMorphCategoryAllowed(mt.category, capabilities)) {
            continue;
        }
        const float baseWeight = morphState.morphWeight(mt.morphId).value_or(mt.defaultWeight);
        effectiveWeights[mt.morphId] = baseWeight;
    }

    if (capabilities.expressionControls) {
        for (const auto& expr : asset.expressions) {
            const float exprW = morphState.expressionWeight(expr.expressionId).value_or(0.0f);
            if (exprW == 0.0f) {
                continue;
            }
            for (const auto& b : expr.bindings) {
                const auto categoryIt = morphCategories.find(b.morphId);
                if (categoryIt == morphCategories.end() ||
                    categoryIt->second != uvw::asset::MorphCategory::Expression) {
                    continue;
                }
                auto it = effectiveWeights.find(b.morphId);
                if (it != effectiveWeights.end()) {
                    it->second += exprW * b.weightMultiplier;
                }
            }
        }
    }

    for (const auto& mt : asset.morphTargets) {
        if (mt.meshIndex != meshIndex) {
            continue;
        }
        auto it = effectiveWeights.find(mt.morphId);
        if (it == effectiveWeights.end()) {
            continue;
        }
        const float w = std::clamp(it->second, mt.minWeight, mt.maxWeight);
        if (w == 0.0f) {
            continue;
        }
        for (std::size_t v = 0; v < vCount && v < mt.positionDeltas.size(); ++v) {
            outDeltas.positionDeltas[v] += w * mt.positionDeltas[v];
        }
        for (std::size_t v = 0; v < vCount && v < mt.normalDeltas.size(); ++v) {
            outDeltas.normalDeltas[v] += w * mt.normalDeltas[v];
        }
        for (std::size_t v = 0; v < vCount && v < mt.tangentDeltas.size(); ++v) {
            outDeltas.tangentDeltas[v] += w * mt.tangentDeltas[v];
        }
    }

    return true;
}

} // namespace uvw::runtime::avatar
