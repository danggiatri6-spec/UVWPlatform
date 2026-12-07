#pragma once

#include <cstdint>
#include <span>
#include <span>
#include <string>
#include <vector>

#include "uvw/asset/UvTriangleRasterizer.hpp"

namespace uvw::asset {

/// Stable caller-defined semantic region identifiers. Zero is reserved as invalid.
using SurfaceRegionId = std::uint32_t;

struct SurfaceRegionCompatibility {
    SurfaceRegionId targetRegionId = 0;
    SurfaceRegionId sourceRegionId = 0;
};

struct SurfaceMappingOptions {
    /// Source and target meshes must already share the same model coordinate space.
    float maximumDistance = 0.03f;
    /// Signed dot product threshold. Opposing surface orientation is rejected.
    float minimumNormalAgreement = 0.25f;
    std::uint32_t leafTriangleCount = 8;

    /// Enable fail-closed semantic filtering. When enabled, both region arrays
    /// must be supplied and contain one entry per source triangle / target sample.
    bool requireRegionConstraints = false;
    std::span<const SurfaceRegionId> sourceTriangleRegionIds{};
    std::span<const SurfaceRegionId> targetSampleRegionIds{};
    /// Explicit allow-list; no implicit cross-region or left/right matching.
    std::span<const SurfaceRegionCompatibility> compatibleRegions{};
};

struct SurfaceMappingSample {
    std::uint32_t targetX = 0;
    std::uint32_t targetY = 0;
    std::uint32_t targetTriangleIndex = 0;
    SurfaceRegionId requestedRegionId = 0;
    SurfaceRegionId matchedRegionId = 0;
    glm::vec3 targetBarycentric{1.0f, 0.0f, 0.0f};

    std::uint32_t sourceTriangleIndex = 0;
    glm::vec3 sourceBarycentric{1.0f, 0.0f, 0.0f};
    glm::vec3 sourcePosition{0.0f};
    glm::vec3 sourceNormal{0.0f, 0.0f, 1.0f};

    float distance = 0.0f;
    float normalAgreement = 1.0f;
    float confidence = 0.0f;
    bool mapped = false;
};

struct SurfaceMappingReport {
    bool valid = false;
    bool complete = false;
    std::vector<std::string> errors;
    std::vector<SurfaceMappingSample> samples;
    std::uint32_t mappedSampleCount = 0;
    std::uint32_t unmappedSampleCount = 0;
    std::uint32_t rejectedByDistanceCount = 0;
    std::uint32_t rejectedByNormalCount = 0;
    std::uint32_t rejectedByRegionCount = 0;
    std::uint32_t degenerateSourceTriangleCount = 0;
};

/// Builds a CPU BVH over source triangles and maps target UV texel samples
/// to the nearest compatible source surface triangle.
///
/// IMPORTANT: source and target positions must be in the same model coordinate
/// space and unit system. This performs geometric proximity matching, not
/// semantic/anatomical correspondence unless explicit region constraints are supplied.
class SurfaceMapper {
public:
    [[nodiscard]] static SurfaceMappingReport mapUvSamples(
        const MeshData& sourceMesh,
        const MeshData& targetMesh,
        std::span<const UvRasterizedTexel> targetSamples,
        const SurfaceMappingOptions& options = {});
};

} // namespace uvw::asset
