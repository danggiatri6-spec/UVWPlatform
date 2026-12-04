#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include "uvw/import/CanonicalBoneMapper.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <uvw/avatar/CanonicalBoneTable.generated.hpp>

#include "ImportDiagnostics.hpp"

namespace uvw::import {

struct BvhSourceJoint {
    std::string name;
    std::int32_t parentIndex = -1;
    glm::vec3 offsetMeters{0.0f};
    uvw::avatar::BoneID canonicalBoneId = uvw::avatar::kInvalidBoneID;
    std::vector<std::string> channels;
    glm::quat sourceToCanonicalRotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::quat restLocalRotation{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasExplicitRestRotation = false;
    bool hasExplicitAxisCorrection = false;
};

struct BvhAnimationImportResult {
    bool success = false;
    std::vector<uvw::runtime::avatar::AnimationClip> animations;
    std::vector<ImportDiagnostic> diagnostics;
    std::vector<BvhSourceJoint> sourceSkeleton;
    std::size_t frameCount = 0;
    float frameTimeSeconds = 0.0f;
};

struct BvhImportOptions {
    // BVH has no standardized distance unit. The default assumes source offsets
    // and position channels are centimeters; callers may explicitly override it.
    float translationScaleToMeters = 0.01f;
    CanonicalBoneMappingOptions boneMapping{};
    // Optional explicit per-joint local-axis calibration, keyed by normalized source joint name.
    std::unordered_map<std::string, glm::quat> sourceToCanonicalAxisCorrections;
    // Optional calibrated local rest rotations. BVH channel deltas are composed on top.
    std::unordered_map<std::string, glm::quat> restLocalRotations;
};

/// Imports BVH hierarchy and motion data into UVW canonical BoneID animation clips.
class BvhAnimationImporter {
public:
    [[nodiscard]] BvhAnimationImportResult importFromText(
        std::string_view bvhText,
        const BvhImportOptions& options = {}) const;
};

} // namespace uvw::import
