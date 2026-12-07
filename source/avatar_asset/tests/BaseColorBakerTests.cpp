#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <vector>

#include "uvw/asset/BaseColorBaker.hpp"

using namespace uvw::asset;

namespace {

MeshData makePlane() {
    MeshData mesh;
    mesh.name = "Plane";
    mesh.positions = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    mesh.normals = std::vector<glm::vec3>(4, glm::vec3{0, 0, 1});
    mesh.texCoords0 = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}

} // namespace

TEST_CASE("BaseColor baker transfers decoded source pixels to target UV texels", "[avatar][bake]") {
    const auto sourceMesh = makePlane();
    const auto targetMesh = makePlane();
    UvRasterizationOptions rasterOptions;
    rasterOptions.width = 8;
    rasterOptions.height = 8;
    const auto raster = UvTriangleRasterizer::rasterize(targetMesh, rasterOptions);
    REQUIRE(raster.valid);

    SurfaceMappingOptions mappingOptions;
    mappingOptions.maximumDistance = 0.1f;
    mappingOptions.minimumNormalAgreement = 0.5f;
    const auto mapping = SurfaceMapper::mapUvSamples(
        sourceMesh, targetMesh, raster.texels, mappingOptions);
    REQUIRE(mapping.valid);
    REQUIRE(mapping.complete);

    Rgba8Image sourceImage;
    sourceImage.width = 2;
    sourceImage.height = 2;
    sourceImage.colorEncoding = ImageColorEncoding::SRgb;
    sourceImage.pixels = {
        64, 128, 192, 255, 64, 128, 192, 255,
        64, 128, 192, 255, 64, 128, 192, 255
    };

    BaseColorBakeOptions bakeOptions;
    bakeOptions.outputWidth = 8;
    bakeOptions.outputHeight = 8;
    const auto baked = BaseColorBaker::bake(sourceMesh, sourceImage, mapping, bakeOptions);

    REQUIRE(baked.valid);
    REQUIRE(baked.complete);
    REQUIRE(baked.bakedTexelCount == raster.texels.size());
    REQUIRE(baked.unmappedTexelCount == 0);
    for (std::size_t i = 0; i < baked.coverageMask.size(); ++i) {
        if (baked.coverageMask[i] == 0U) continue;
        const std::size_t offset = i * 4U;
        REQUIRE(baked.image.pixels[offset] == 64U);
        REQUIRE(baked.image.pixels[offset + 1U] == 128U);
        REQUIRE(baked.image.pixels[offset + 2U] == 192U);
        REQUIRE(baked.image.pixels[offset + 3U] == 255U);
    }
}

TEST_CASE("BaseColor baker rejects invalid source images and mapping coordinates", "[avatar][bake]") {
    const auto sourceMesh = makePlane();
    const auto targetMesh = makePlane();
    UvRasterizationOptions rasterOptions;
    rasterOptions.width = 4;
    rasterOptions.height = 4;
    const auto raster = UvTriangleRasterizer::rasterize(targetMesh, rasterOptions);
    SurfaceMappingOptions mappingOptions;
    mappingOptions.maximumDistance = 0.1f;
    const auto mapping = SurfaceMapper::mapUvSamples(
        sourceMesh, targetMesh, raster.texels, mappingOptions);

    Rgba8Image invalidImage;
    invalidImage.width = 2;
    invalidImage.height = 2;
    invalidImage.pixels = {255, 255, 255};

    REQUIRE_FALSE(BaseColorBaker::bake(sourceMesh, invalidImage, mapping).valid);

    Rgba8Image validImage;
    validImage.width = 1;
    validImage.height = 1;
    validImage.pixels = {255, 255, 255, 255};

    auto invalidMapping = mapping;
    invalidMapping.samples[0].targetX = 99;
    REQUIRE_FALSE(BaseColorBaker::bake(sourceMesh, validImage, invalidMapping,
        BaseColorBakeOptions{4, 4, true}).valid);
}

TEST_CASE("BaseColor baker respects bottom-left UV and top-left image origins", "[avatar][bake]") {
    const auto sourceMesh = makePlane();
    Rgba8Image sourceImage;
    sourceImage.width = 2;
    sourceImage.height = 2;
    sourceImage.colorEncoding = ImageColorEncoding::Linear;
    // Top row: red, green. Bottom row: blue, white.
    sourceImage.pixels = {
        255, 0, 0, 255, 0, 255, 0, 255,
        0, 0, 255, 255, 255, 255, 255, 255
    };

    SurfaceMappingReport mapping;
    mapping.valid = true;
    mapping.complete = true;
    SurfaceMappingSample sample;
    sample.targetX = 0;
    sample.targetY = 0;
    sample.sourceTriangleIndex = 0;
    sample.sourceBarycentric = {1.0f, 0.0f, 0.0f};
    sample.mapped = true;
    mapping.samples.push_back(sample);

    const auto baked = BaseColorBaker::bake(
        sourceMesh, sourceImage, mapping, BaseColorBakeOptions{1, 1, true});
    REQUIRE(baked.valid);
    REQUIRE(baked.complete);
    REQUIRE(baked.image.pixels[0] == 0U);
    REQUIRE(baked.image.pixels[1] == 0U);
    REQUIRE(baked.image.pixels[2] == 255U);
    REQUIRE(baked.image.pixels[3] == 255U);
}
