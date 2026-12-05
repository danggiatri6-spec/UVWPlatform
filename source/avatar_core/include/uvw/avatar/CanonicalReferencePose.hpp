#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include <glm/glm.hpp>

#include "CanonicalBoneRegistry.hpp"
#include "MathTypes.hpp"
#include "SkeletonDefinition.hpp"

namespace uvw::avatar {

/// Parameterized bone-length proportion profile for sharing the Canonical Skeleton across body types/genders.
struct BodyProportionProfile {
    float heightScale = 1.0f;
    float shoulderWidthScale = 1.0f;
    float pelvisWidthScale = 1.0f;
    float armLengthScale = 1.0f;
    float legLengthScale = 1.0f;

    [[nodiscard]] static constexpr BodyProportionProfile maleDefault() noexcept {
        return BodyProportionProfile{1.03f, 1.06f, 0.96f, 1.02f, 1.02f};
    }

    [[nodiscard]] static constexpr BodyProportionProfile femaleDefault() noexcept {
        return BodyProportionProfile{0.96f, 0.92f, 1.04f, 0.96f, 0.97f};
    }
};

/**
 * CanonicalReferencePose defines the standard T-Pose reference used for
 * bone semantics, animation retargeting, and skeleton calibration.
 * Distinct from BindPose (which stores mesh skinning IBMs and may be A-Pose).
 */
class CanonicalReferencePose {
public:
    /// Builds the standard canonical T-Pose for all registered Core + Extended bones.
    [[nodiscard]] static CanonicalReferencePose buildCanonicalTPose();

    /// Builds a proportion-scaled canonical T-Pose for male/female/custom body proportions.
    [[nodiscard]] static CanonicalReferencePose buildScaledTPose(const BodyProportionProfile& profile);

    /// Captures reference transforms from a SkeletonDefinition + CanonicalRigBinding.
    [[nodiscard]] bool buildFromSkeleton(const SkeletonDefinition& skeleton, const CanonicalRigBinding& binding);

    [[nodiscard]] bool isEmpty() const noexcept { return _localTransforms.empty(); }
    [[nodiscard]] bool hasBone(BoneID id) const noexcept { return _localTransforms.contains(id); }

    [[nodiscard]] const Transform* localTransform(BoneID id) const noexcept;
    [[nodiscard]] const glm::mat4* modelMatrix(BoneID id) const noexcept;
    [[nodiscard]] const glm::vec3* referenceDirection(BoneID id) const noexcept;

private:
    std::unordered_map<BoneID, Transform> _localTransforms;
    std::unordered_map<BoneID, glm::mat4> _modelMatrices;
    std::unordered_map<BoneID, glm::vec3> _referenceDirections;
};

struct ReferencePoseValidationResult {
    bool valid = true;
    std::vector<std::string> errors;
};

class ReferencePoseValidator {
public:
    /**
     * Validates a CanonicalReferencePose.
     * Symmetry is only enforced for the canonical T-Pose (when binding == nullptr or
     * enforceSymmetry == true). Actual imported avatars may have legitimate L/R asymmetry.
     */
    [[nodiscard]] static ReferencePoseValidationResult validate(
        const CanonicalReferencePose& refPose,
        const CanonicalRigBinding* binding = nullptr,
        bool enforceSymmetry = false);
};

} // namespace uvw::avatar
