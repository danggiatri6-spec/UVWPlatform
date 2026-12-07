#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "uvw/asset/UvTriangleRasterizer.hpp"

namespace uvw::asset {

struct SurfaceMappingOptions {
    /// Source and target meshes must already share the same model coordinate space.
    float maximumDistance = 0.03f;
    /// Signed dot product threshold. Opposing surface orientation is rejected.
    float minimumNormalAgreement = 0.25f;
    std::uint32_t leafTriangleCount = 8;
};

struct SurfaceMappingSample {
    std::uint32_t targetX = 0;
    std::uint32_t targetY = 0;
    std::uint32_t targetTriangleIndex = 0;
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
    std::uint32_t degenerateSourceTriangleCount = 0;
};

/// Builds a CPU BVH over source triangles and maps target UV texel samples
/// to the nearest compatible source surface triangle.
///
/// IMPORTANT: source and target positions must be in the same model coordinate
/// space and unit system. This performs geometric proximity matching, not
/// semantic/anatomical correspondence.
class SurfaceMapper {
public:
    [[nodiscard]] static SurfaceMappingReport mapUvSamples(
        const MeshData& sourceMesh,
        const MeshData& targetMesh,
        std::span<const UvRasterizedTexel> targetSamples,
        const SurfaceMappingOptions& options = {});
};

} // namespace uvw::asset
