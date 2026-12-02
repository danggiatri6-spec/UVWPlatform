#pragma once

#include <cstdint>
#include <string>

#include "MathTypes.hpp"

namespace uvw::avatar {

using JointIndex = std::int32_t;
inline constexpr JointIndex kInvalidJointIndex = -1;

/// Single joint entry inside a SkeletonDefinition.
struct JointDefinition {
    std::string name;
    JointIndex parentIndex = kInvalidJointIndex;
    Transform localBindTransform{};
};

} // namespace uvw::avatar
