#include "uvw/avatar/SkeletonValidator.hpp"

#include <cmath>
#include <unordered_set>

namespace uvw::avatar {

ValidationResult SkeletonValidator::validate(const SkeletonDefinition& skeleton) {
    ValidationResult res;
    if (skeleton.isEmpty()) {
        res.valid = false;
        res.errors.emplace_back("Skeleton has no joints.");
        return res;
    }

    const auto& joints = skeleton.joints();
    std::unordered_set<std::string> seenNames;

    for (std::size_t i = 0; i < joints.size(); ++i) {
        const JointDefinition& j = joints[i];
        const auto idx = static_cast<JointIndex>(i);

        if (j.name.empty()) {
            res.valid = false;
            res.errors.emplace_back("Joint at index " + std::to_string(i) + " has empty name.");
        } else if (!seenNames.insert(j.name).second) {
            res.valid = false;
            res.errors.emplace_back("Duplicate joint name: " + j.name);
        }

        if (j.parentIndex != kInvalidJointIndex) {
            if (j.parentIndex < 0 || j.parentIndex >= static_cast<JointIndex>(joints.size())) {
                res.valid = false;
                res.errors.emplace_back("Joint '" + j.name + "' has out-of-range parent index.");
            } else if (j.parentIndex >= idx) {
                // Enforces parent-before-child topological ordering and prevents cycles/self-parenting.
                res.valid = false;
                res.errors.emplace_back("Joint '" + j.name + "' violates parent-before-child order.");
            }
        }

        if (!j.localBindTransform.isFinite()) {
            res.valid = false;
            res.errors.emplace_back("Joint '" + j.name + "' has non-finite bind transform.");
        } else {
            if (!j.localBindTransform.hasValidScale()) {
                res.valid = false;
                res.errors.emplace_back("Joint '" + j.name + "' has near-zero scale.");
            }
            if (!j.localBindTransform.isValidRotation()) {
                res.valid = false;
                res.errors.emplace_back("Joint '" + j.name + "' has zero-length rotation quaternion.");
            }
        }
    }

    return res;
}

} // namespace uvw::avatar
