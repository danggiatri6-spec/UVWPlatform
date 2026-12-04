#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <uvw/avatar/CanonicalBoneTable.generated.hpp>
#include <uvw/avatar/MathTypes.hpp>
namespace uvw::import {
enum class SourceSkeletonFormat : std::uint8_t { Unknown, Gltf, Bvh };
enum class SourceCoordinateSystem : std::uint8_t { Unknown, UVW, Gltf, BvhUnspecified };
struct SkeletonProfileJoint {
    std::int32_t sourceIndex = -1;
    std::string name;
    std::int32_t parentIndex = -1;
    uvw::avatar::BoneID canonicalBoneId = uvw::avatar::kInvalidBoneID;
    uvw::avatar::Transform restLocal{};
    uvw::avatar::Transform restModel{};
    float segmentLengthMeters = 0.0f;
    bool hasRestModel = false;
    bool isDeforming = false;
    bool isHelper = false;
    bool hasDeformationRole = false;
    bool isEndSite = false;
    bool hasInverseBindMatrix = false;
    glm::mat4 inverseBindMatrix{1.0f};
    glm::quat sourceToCanonicalRotation{1.0f, 0.0f, 0.0f, 0.0f};
    bool hasExplicitRestRotation = false;
    bool hasExplicitAxisCorrection = false;
};
struct SkeletonProfile {
    SourceSkeletonFormat sourceFormat = SourceSkeletonFormat::Unknown;
    SourceCoordinateSystem coordinateSystem = SourceCoordinateSystem::Unknown;
    float translationUnitToMeters = 1.0f;
    std::vector<SkeletonProfileJoint> joints;
    [[nodiscard]] bool validate() const;
};
using SourceSkeletonProfile = SkeletonProfile;
} // namespace uvw::import
