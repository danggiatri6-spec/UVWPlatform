#include "uvw/asset/UvTriangleRasterizer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace uvw::asset {
namespace {

struct DVec2 {
    double x = 0.0;
    double y = 0.0;
};

[[nodiscard]] double edge(const DVec2& a, const DVec2& b, const DVec2& p) noexcept {
    return (p.x - a.x) * (b.y - a.y) - (p.y - a.y) * (b.x - a.x);
}

[[nodiscard]] bool finiteUv(const glm::vec2& uv) noexcept {
    return std::isfinite(uv.x) && std::isfinite(uv.y);
}

[[nodiscard]] bool insideUnitSquare(const glm::vec2& uv) noexcept {
    constexpr float epsilon = 1.0e-6f;
    return uv.x >= -epsilon && uv.x <= 1.0f + epsilon &&
           uv.y >= -epsilon && uv.y <= 1.0f + epsilon;
}

[[nodiscard]] bool isTopLeft(const DVec2& a, const DVec2& b) noexcept {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    return dy < 0.0 || (dy == 0.0 && dx > 0.0);
}

[[nodiscard]] bool barycentric(
    const DVec2& a,
    const DVec2& b,
    const DVec2& c,
    const DVec2& p,
    double tolerance,
    glm::vec3& result) noexcept {
    const double denominator = edge(a, b, c);
    if (std::abs(denominator) <= 1.0e-12) {
        return false;
    }

    const double e0 = edge(b, c, p);
    const double e1 = edge(c, a, p);
    const double e2 = edge(a, b, p);
    const double orientation = denominator > 0.0 ? 1.0 : -1.0;
    const double edgeTolerance = tolerance * std::abs(denominator);

    if (orientation * e0 < -edgeTolerance ||
        orientation * e1 < -edgeTolerance ||
        orientation * e2 < -edgeTolerance) {
        return false;
    }

    // Top-left fill convention gives shared UV edges to exactly one triangle.
    if (std::abs(e0) <= edgeTolerance &&
        !(orientation > 0.0 ? isTopLeft(b, c) : isTopLeft(c, b))) {
        return false;
    }
    if (std::abs(e1) <= edgeTolerance &&
        !(orientation > 0.0 ? isTopLeft(c, a) : isTopLeft(a, c))) {
        return false;
    }
    if (std::abs(e2) <= edgeTolerance &&
        !(orientation > 0.0 ? isTopLeft(a, b) : isTopLeft(b, a))) {
        return false;
    }

    const double w0 = e0 / denominator;
    const double w1 = e1 / denominator;
    const double w2 = e2 / denominator;

    const double sum = w0 + w1 + w2;
    if (!std::isfinite(sum) || std::abs(sum) <= 1.0e-12) {
        return false;
    }

    result = glm::vec3{
        static_cast<float>(w0 / sum),
        static_cast<float>(w1 / sum),
        static_cast<float>(w2 / sum)};
    return true;
}

[[nodiscard]] std::uint64_t texelKey(std::uint32_t x, std::uint32_t y) noexcept {
    return (static_cast<std::uint64_t>(y) << 32U) | static_cast<std::uint64_t>(x);
}

} // namespace

UvRasterizationReport UvTriangleRasterizer::rasterize(
    const MeshData& mesh,
    const UvRasterizationOptions& options) {
    UvRasterizationReport report;

    if (options.width == 0 || options.height == 0) {
        report.errors.emplace_back("UV rasterization dimensions must be non-zero.");
        return report;
    }
    if (!std::isfinite(options.barycentricTolerance) || options.barycentricTolerance < 0.0f) {
        report.errors.emplace_back("Barycentric tolerance must be finite and non-negative.");
        return report;
    }
    if (mesh.texCoords0.size() != mesh.positions.size() || mesh.positions.empty()) {
        report.errors.emplace_back("Mesh must have one UV0 coordinate per position.");
        return report;
    }
    if (mesh.indices.empty() || (mesh.indices.size() % 3U) != 0U) {
        report.errors.emplace_back("Mesh indices must contain a non-empty triangle list.");
        return report;
    }

    std::unordered_map<std::uint64_t, std::size_t> firstOwner;
    const std::size_t triangleCount = mesh.indices.size() / 3U;

    for (std::size_t triangle = 0; triangle < triangleCount; ++triangle) {
        const std::uint32_t i0 = mesh.indices[triangle * 3U];
        const std::uint32_t i1 = mesh.indices[triangle * 3U + 1U];
        const std::uint32_t i2 = mesh.indices[triangle * 3U + 2U];

        if (i0 >= mesh.texCoords0.size() ||
            i1 >= mesh.texCoords0.size() ||
            i2 >= mesh.texCoords0.size()) {
            ++report.outOfRangeTriangleCount;
            continue;
        }

        const glm::vec2 uv0 = mesh.texCoords0[i0];
        const glm::vec2 uv1 = mesh.texCoords0[i1];
        const glm::vec2 uv2 = mesh.texCoords0[i2];

        if (!finiteUv(uv0) || !finiteUv(uv1) || !finiteUv(uv2) ||
            !insideUnitSquare(uv0) || !insideUnitSquare(uv1) || !insideUnitSquare(uv2)) {
            ++report.outOfRangeTriangleCount;
            continue;
        }

        // Convert UV bottom-left origin to pixel-space top-left origin.
        const DVec2 a{static_cast<double>(uv0.x) * options.width,
                      (1.0 - static_cast<double>(uv0.y)) * options.height};
        const DVec2 b{static_cast<double>(uv1.x) * options.width,
                      (1.0 - static_cast<double>(uv1.y)) * options.height};
        const DVec2 c{static_cast<double>(uv2.x) * options.width,
                      (1.0 - static_cast<double>(uv2.y)) * options.height};

        const double signedArea = edge(a, b, c);
        if (!std::isfinite(signedArea) || std::abs(signedArea) <= 1.0e-12) {
            ++report.degenerateTriangleCount;
            continue;
        }

        const double minXd = std::min({a.x, b.x, c.x});
        const double maxXd = std::max({a.x, b.x, c.x});
        const double minYd = std::min({a.y, b.y, c.y});
        const double maxYd = std::max({a.y, b.y, c.y});

        const auto clampX = [&options](double value) {
            const double clamped = std::clamp(value, 0.0, static_cast<double>(options.width - 1U));
            return static_cast<std::uint32_t>(clamped);
        };
        const auto clampY = [&options](double value) {
            const double clamped = std::clamp(value, 0.0, static_cast<double>(options.height - 1U));
            return static_cast<std::uint32_t>(clamped);
        };

        // Test texel centers, not corners.
        const std::uint32_t minX = clampX(std::ceil(minXd - 0.5));
        const std::uint32_t maxX = clampX(std::floor(maxXd - 0.5));
        const std::uint32_t minY = clampY(std::ceil(minYd - 0.5));
        const std::uint32_t maxY = clampY(std::floor(maxYd - 0.5));

        if (minXd > static_cast<double>(options.width) ||
            maxXd < 0.0 || minYd > static_cast<double>(options.height) || maxYd < 0.0 ||
            minX > maxX || minY > maxY) {
            continue;
        }

        for (std::uint32_t y = minY; y <= maxY; ++y) {
            for (std::uint32_t x = minX; x <= maxX; ++x) {
                const DVec2 p{static_cast<double>(x) + 0.5,
                              static_cast<double>(y) + 0.5};
                glm::vec3 weights;
                if (!barycentric(a, b, c, p,
                                 static_cast<double>(options.barycentricTolerance), weights)) {
                    continue;
                }

                const auto key = texelKey(x, y);
                const bool inserted = firstOwner.emplace(key, report.texels.size()).second;
                if (!inserted) {
                    ++report.overlappingTexelCount;
                    if (options.overlapPolicy == UvOverlapPolicy::KeepFirstTriangle) {
                        continue;
                    }
                    continue;
                }

                report.texels.push_back(UvRasterizedTexel{
                    x, y, static_cast<std::uint32_t>(triangle), weights});
            }
        }
    }

    if (report.outOfRangeTriangleCount > 0U) {
        report.errors.emplace_back("One or more triangles reference invalid or out-of-range UV0 coordinates.");
    }
    if (report.overlappingTexelCount > 0U &&
        options.overlapPolicy == UvOverlapPolicy::Reject) {
        report.errors.emplace_back("UV triangles overlap in texel space; choose an explicit overlap policy or fix the UV layout.");
    }

    report.valid = report.errors.empty();
    return report;
}

} // namespace uvw::asset
