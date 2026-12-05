#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "AssetTypes.hpp"

namespace uvw::asset {

enum class MorphCategory : std::uint8_t {
    Body = 0,
    Face,
    Expression,
    Custom,
    Muscle,
};

/// Morph target data bound to a specific MeshData (1:1 vertex order).
struct MorphTargetData {
    std::string morphId;
    std::string name;
    MorphCategory category = MorphCategory::Expression;
    std::uint32_t meshIndex = 0;

    std::vector<glm::vec3> positionDeltas;
    std::vector<glm::vec3> normalDeltas;
    std::vector<glm::vec3> tangentDeltas;

    float defaultWeight = 0.0f;
    float minWeight = 0.0f;
    float maxWeight = 1.0f;

    std::vector<std::string> expressionTags;
    AssetExtensions extensions;

    [[nodiscard]] bool hasValidWeightRange() const noexcept;
};

struct MorphTargetBinding {
    std::string morphId;
    float weightMultiplier = 1.0f;
};

/// Logical expression (e.g. "smile", "blink_left") driving one or more MorphTargets across multiple meshes.
struct LogicalExpression {
    std::string expressionId;
    std::string displayName;
    std::vector<MorphTargetBinding> bindings;
    AssetExtensions extensions;
};

} // namespace uvw::asset
