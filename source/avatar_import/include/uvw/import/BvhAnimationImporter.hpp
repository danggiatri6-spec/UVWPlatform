#pragma once

#include <string_view>

#include "ImportDiagnostics.hpp"

namespace uvw::import {

struct AnimationImportResult {
    bool success = false;
    std::vector<uvw::runtime::avatar::AnimationClip> animations;
    std::vector<ImportDiagnostic> diagnostics;
};

struct BvhImportOptions {
    // BVH has no standardized distance unit. The default assumes source offsets
    // and position channels are centimeters; callers may explicitly override it.
    float translationScaleToMeters = 0.01f;
};

/// Imports BVH hierarchy and motion data into UVW canonical BoneID animation clips.
class BvhAnimationImporter {
public:
    [[nodiscard]] AnimationImportResult importFromText(
        std::string_view bvhText,
        const BvhImportOptions& options = {}) const;
};

} // namespace uvw::import
