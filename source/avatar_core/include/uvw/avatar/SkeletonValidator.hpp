#pragma once

#include <string>
#include <vector>

#include "SkeletonDefinition.hpp"

namespace uvw::avatar {

struct ValidationResult {
    bool valid = true;
    std::vector<std::string> errors;
};

/// Validates skeleton topology, parent-before-child ordering, transform sanity, and bind invertibility.
class SkeletonValidator {
public:
    [[nodiscard]] static ValidationResult validate(const SkeletonDefinition& skeleton);
};

} // namespace uvw::avatar
