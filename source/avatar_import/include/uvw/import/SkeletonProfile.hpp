#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <uvw/avatar/CanonicalBoneTable.generated.hpp>
#include <uvw/avatar/MathTypes.hpp>
namespace uvw::import {
struct SkeletonProfileJoint {
    std::string name;
    std::int32_t parentIndex = -1;
    uvw::avatar::BoneID canonicalBoneId = uvw::avatar::kInvalidBoneID;
    uvw::avatar::Transform restLocal{};
    glm::quat sourceToCanonicalRotation{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasExplicitRestRotation = false;
};
struct SkeletonProfile {
    std::vector<SkeletonProfileJoint> joints;
    [[nodiscard]] bool validate() const;
};
} // namespace uvw::import
