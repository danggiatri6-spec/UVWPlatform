#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "uvw/asset/SurfaceMapper.hpp"

using namespace uvw::asset;

namespace {

MeshData makePlane(float z, bool reverseWinding = false) {
    MeshData mesh;
    mesh.name = "Plane";
    mesh.positions = {{0, 0, z}, {1, 0, z}, {1, 1, z}, {0, 1, z}};
    mesh.normals = std::vector<glm::vec3>(4, reverseWinding
        ? glm::vec3{0, 0, -1} : glm::vec3{0, 0, 1});
    mesh.indices = reverseWinding
        ? std::vector<std::uint32_t>{0, 2, 1, 0, 3, 2}
        : std::vector<std::uint32_t>{0, 1, 2, 0, 2, 3};
    return mesh;
}

std::vector<UvRasterizedTexel> makeSamples() {
    return {
        {2, 3, 0, {0.5f, 0.25f, 0.25f}},
        {5, 7, 1, {0.25f, 0.5f, 0.25f}}
    };
}

} // namespace

TEST_CASE("Surface mapper finds nearest source triangles and normalized barycentrics", "[avatar][surface]") {
    const auto source = makePlane(0.0f);
    const auto target = makePlane(0.01f);
    const auto samples = makeSamples();

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;
    options.minimumNormalAgreement = 0.5f;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE(report.valid);
    REQUIRE(report.complete);
    REQUIRE(report.mappedSampleCount == samples.size());
    REQUIRE(report.unmappedSampleCount == 0);

    for (const auto& sample : report.samples) {
        REQUIRE(sample.mapped);
        REQUIRE(std::abs(sample.distance - 0.01f) < 1.0e-5f);
        const float sum = sample.sourceBarycentric.x +
                          sample.sourceBarycentric.y +
                          sample.sourceBarycentric.z;
        REQUIRE(std::abs(sum - 1.0f) < 1.0e-5f);
        REQUIRE(sample.confidence >= 0.0f);
        REQUIRE(sample.confidence <= 1.0f);
    }
}

TEST_CASE("Surface mapper rejects samples outside maximum distance", "[avatar][surface]") {
    const auto source = makePlane(0.0f);
    const auto target = makePlane(1.0f);
    const auto samples = makeSamples();

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE(report.valid);
    REQUIRE_FALSE(report.complete);
    REQUIRE(report.mappedSampleCount == 0);
    REQUIRE(report.rejectedByDistanceCount == samples.size());
}

TEST_CASE("Surface mapper rejects opposing surface normals", "[avatar][surface]") {
    const auto source = makePlane(0.0f, true);
    const auto target = makePlane(0.0f);
    const auto samples = makeSamples();

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;
    options.minimumNormalAgreement = 0.5f;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE(report.valid);
    REQUIRE_FALSE(report.complete);
    REQUIRE(report.rejectedByNormalCount == samples.size());
}

TEST_CASE("Surface mapper validates mesh inputs and sample barycentrics", "[avatar][surface]") {
    auto source = makePlane(0.0f);
    auto target = makePlane(0.0f);
    auto samples = makeSamples();

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;

    source.indices[0] = 999;
    REQUIRE_FALSE(SurfaceMapper::mapUvSamples(source, target, samples, options).valid);

    source = makePlane(0.0f);
    samples[0].targetBarycentric = {2.0f, 0.0f, 0.0f};
    REQUIRE_FALSE(SurfaceMapper::mapUvSamples(source, target, samples, options).valid);
}

TEST_CASE("Surface mapper accepts a candidate exactly at the maximum distance", "[avatar][surface]") {
    const auto source = makePlane(0.0f);
    const auto target = makePlane(0.1f);
    const auto samples = makeSamples();

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;
    options.minimumNormalAgreement = 0.5f;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE(report.valid);
    REQUIRE(report.complete);
    REQUIRE(report.mappedSampleCount == samples.size());
}


TEST_CASE("Surface mapper filters BVH candidates by explicit semantic region", "[avatar][surface][regions]") {
    const auto source = makePlane(0.0f);
    const auto target = makePlane(0.01f);
    const auto samples = makeSamples();

    const std::vector<SurfaceRegionId> sourceRegions{101U, 202U};
    const std::vector<SurfaceRegionId> targetRegions{101U, 202U};
    const std::vector<SurfaceRegionCompatibility> allowList{
        {101U, 101U},
        {202U, 202U}
    };

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;
    options.minimumNormalAgreement = 0.5f;
    options.requireRegionConstraints = true;
    options.sourceTriangleRegionIds = sourceRegions;
    options.targetSampleRegionIds = targetRegions;
    options.compatibleRegions = allowList;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE(report.valid);
    REQUIRE(report.complete);
    REQUIRE(report.samples.size() == 2U);
    REQUIRE(report.samples[0].requestedRegionId == 101U);
    REQUIRE(report.samples[0].matchedRegionId == 101U);
    REQUIRE(report.samples[1].requestedRegionId == 202U);
    REQUIRE(report.samples[1].matchedRegionId == 202U);
}

TEST_CASE("Surface mapper never falls back across a forbidden region boundary", "[avatar][surface][regions]") {
    const auto source = makePlane(0.0f);
    const auto target = makePlane(0.01f);
    const auto samples = makeSamples();

    // Both source triangles are region 202. The target requests region 101.
    const std::vector<SurfaceRegionId> sourceRegions{202U, 202U};
    const std::vector<SurfaceRegionId> targetRegions{101U, 101U};
    const std::vector<SurfaceRegionCompatibility> allowList{{101U, 101U}};

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;
    options.requireRegionConstraints = true;
    options.sourceTriangleRegionIds = sourceRegions;
    options.targetSampleRegionIds = targetRegions;
    options.compatibleRegions = allowList;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE(report.valid);
    REQUIRE_FALSE(report.complete);
    REQUIRE(report.mappedSampleCount == 0U);
    REQUIRE(report.unmappedSampleCount == samples.size());
    REQUIRE(report.rejectedByRegionCount > 0U);
    for (const auto& sample : report.samples) {
        REQUIRE_FALSE(sample.mapped);
        REQUIRE(sample.matchedRegionId == 0U);
    }
}

TEST_CASE("Surface mapper fails closed when region constraints are incomplete", "[avatar][surface][regions]") {
    const auto source = makePlane(0.0f);
    const auto target = makePlane(0.01f);
    const auto samples = makeSamples();

    SurfaceMappingOptions options;
    options.maximumDistance = 0.1f;
    options.requireRegionConstraints = true;

    const auto report = SurfaceMapper::mapUvSamples(source, target, samples, options);
    REQUIRE_FALSE(report.valid);
    REQUIRE_FALSE(report.errors.empty());
}
