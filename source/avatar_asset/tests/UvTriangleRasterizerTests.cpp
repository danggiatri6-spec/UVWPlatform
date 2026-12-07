#include <catch2/catch_test_macros.hpp>

#include <cmath>

#include "uvw/asset/UvTriangleRasterizer.hpp"

using namespace uvw::asset;

namespace {

MeshData makeUvTriangle() {
    MeshData mesh;
    mesh.name = "UvTriangle";
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
    mesh.texCoords0 = {{0, 0}, {1, 0}, {0, 1}};
    mesh.indices = {0, 1, 2};
    return mesh;
}

} // namespace

TEST_CASE("UV rasterizer covers a triangle and returns normalized barycentrics", "[uv][rasterizer]") {
    const auto mesh = makeUvTriangle();
    UvRasterizationOptions options;
    options.width = 16;
    options.height = 16;

    const auto result = UvTriangleRasterizer::rasterize(mesh, options);
    REQUIRE(result.valid);
    REQUIRE_FALSE(result.texels.empty());
    REQUIRE(result.degenerateTriangleCount == 0);
    REQUIRE(result.outOfRangeTriangleCount == 0);

    for (const auto& texel : result.texels) {
        REQUIRE(texel.targetTriangleIndex == 0);
        const float sum = texel.targetBarycentric.x +
                          texel.targetBarycentric.y +
                          texel.targetBarycentric.z;
        REQUIRE(std::abs(sum - 1.0f) < 1.0e-5f);
        REQUIRE(texel.targetBarycentric.x >= -1.0e-5f);
        REQUIRE(texel.targetBarycentric.y >= -1.0e-5f);
        REQUIRE(texel.targetBarycentric.z >= -1.0e-5f);
    }
}

TEST_CASE("UV rasterizer is independent of triangle winding", "[uv][rasterizer]") {
    auto mesh = makeUvTriangle();
    UvRasterizationOptions options;
    options.width = 16;
    options.height = 16;

    const auto forward = UvTriangleRasterizer::rasterize(mesh, options);
    std::swap(mesh.indices[1], mesh.indices[2]);
    const auto reversed = UvTriangleRasterizer::rasterize(mesh, options);

    REQUIRE(forward.valid);
    REQUIRE(reversed.valid);
    REQUIRE(forward.texels.size() == reversed.texels.size());
}

TEST_CASE("UV rasterizer rejects invalid dimensions, UVs, and index ranges", "[uv][rasterizer]") {
    auto mesh = makeUvTriangle();
    UvRasterizationOptions options;
    options.width = 0;
    REQUIRE_FALSE(UvTriangleRasterizer::rasterize(mesh, options).valid);

    options.width = 16;
    mesh.texCoords0[1].x = 1.5f;
    const auto invalidUv = UvTriangleRasterizer::rasterize(mesh, options);
    REQUIRE_FALSE(invalidUv.valid);
    REQUIRE(invalidUv.outOfRangeTriangleCount == 1);

    mesh = makeUvTriangle();
    mesh.indices[2] = 99;
    const auto invalidIndex = UvTriangleRasterizer::rasterize(mesh, options);
    REQUIRE_FALSE(invalidIndex.valid);
    REQUIRE(invalidIndex.outOfRangeTriangleCount == 1);
}

TEST_CASE("UV rasterizer reports degenerate and overlapping UV triangles", "[uv][rasterizer]") {
    auto degenerate = makeUvTriangle();
    degenerate.texCoords0 = {{0.1f, 0.1f}, {0.5f, 0.5f}, {0.9f, 0.9f}};
    UvRasterizationOptions options;
    options.width = 32;
    options.height = 32;
    const auto degenerateResult = UvTriangleRasterizer::rasterize(degenerate, options);
    REQUIRE(degenerateResult.valid);
    REQUIRE(degenerateResult.degenerateTriangleCount == 1);

    auto overlapping = makeUvTriangle();
    overlapping.positions.insert(overlapping.positions.end(), {{0, 0, 1}, {1, 0, 1}, {0, 1, 1}});
    overlapping.texCoords0.insert(overlapping.texCoords0.end(), {{0, 0}, {1, 0}, {0, 1}});
    overlapping.indices.insert(overlapping.indices.end(), {3, 4, 5});
    const auto rejected = UvTriangleRasterizer::rasterize(overlapping, options);
    REQUIRE_FALSE(rejected.valid);
    REQUIRE(rejected.overlappingTexelCount > 0);

    options.overlapPolicy = UvOverlapPolicy::KeepFirstTriangle;
    const auto deterministic = UvTriangleRasterizer::rasterize(overlapping, options);
    REQUIRE(deterministic.valid);
    REQUIRE(deterministic.overlappingTexelCount > 0);
}
