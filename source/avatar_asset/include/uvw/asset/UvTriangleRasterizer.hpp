#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "uvw/asset/MeshData.hpp"

namespace uvw::asset {

enum class UvOverlapPolicy : std::uint8_t {
    Reject = 0,
    KeepFirstTriangle,
};

struct UvRasterizedTexel {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    std::uint32_t targetTriangleIndex = 0;
    /// Barycentric coordinates relative to targetTriangleIndex's indexed vertices.
    glm::vec3 targetBarycentric{1.0f, 0.0f, 0.0f};
};

struct UvRasterizationOptions {
    std::uint32_t width = 1024;
    std::uint32_t height = 1024;
    float barycentricTolerance = 1.0e-6f;
    UvOverlapPolicy overlapPolicy = UvOverlapPolicy::Reject;
};

struct UvRasterizationReport {
    bool valid = false;
    std::vector<std::string> errors;
    std::vector<UvRasterizedTexel> texels;
    std::uint32_t degenerateTriangleCount = 0;
    std::uint32_t overlappingTexelCount = 0;
    std::uint32_t outOfRangeTriangleCount = 0;
};

/// CPU-only UV0 triangle rasterizer. Texture origin is top-left; UV origin is bottom-left.
/// Input UVs must lie in [0, 1]. Mesh indices are interpreted as triangle lists.
class UvTriangleRasterizer {
public:
    [[nodiscard]] static UvRasterizationReport rasterize(
        const MeshData& mesh,
        const UvRasterizationOptions& options = {});
};

} // namespace uvw::asset
