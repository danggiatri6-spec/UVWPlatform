#include "uvw/asset/SurfaceMapper.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>

namespace uvw::asset {
namespace {

constexpr float kEpsilon = 1.0e-12f;

struct Aabb {
    glm::vec3 min{std::numeric_limits<float>::max()};
    glm::vec3 max{std::numeric_limits<float>::lowest()};

    void expand(const glm::vec3& p) noexcept {
        min = glm::min(min, p);
        max = glm::max(max, p);
    }

    void expand(const Aabb& other) noexcept {
        expand(other.min);
        expand(other.max);
    }
};

struct Triangle {
    std::uint32_t index = 0;
    SurfaceRegionId regionId = 0;
    std::array<std::uint32_t, 3> vertex{};
    Aabb bounds;
    glm::vec3 centroid{0.0f};
    glm::vec3 geometricNormal{0.0f, 0.0f, 1.0f};
};

struct BvhNode {
    Aabb bounds;
    std::uint32_t first = 0;
    std::uint32_t count = 0;
    std::uint32_t left = 0;
    std::uint32_t right = 0;
    bool leaf = false;
};

struct ClosestPoint {
    glm::vec3 position{0.0f};
    glm::vec3 barycentric{1.0f, 0.0f, 0.0f};
    float distanceSquared = std::numeric_limits<float>::max();
    std::uint32_t triangleIndex = 0;
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    bool found = false;
};

[[nodiscard]] bool finiteVec3(const glm::vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

[[nodiscard]] glm::vec3 safeNormalize(const glm::vec3& value, const glm::vec3& fallback) noexcept {
    const float lengthSquared = glm::dot(value, value);
    if (!std::isfinite(lengthSquared) || lengthSquared <= kEpsilon) {
        return fallback;
    }
    return value / std::sqrt(lengthSquared);
}

[[nodiscard]] float distanceSquaredToAabb(const glm::vec3& p, const Aabb& box) noexcept {
    const glm::vec3 q = glm::clamp(p, box.min, box.max);
    const glm::vec3 d = p - q;
    return glm::dot(d, d);
}

/// Closest point and barycentric coordinates using the Voronoi-region method.
[[nodiscard]] bool closestPointOnTriangle(
    const glm::vec3& p,
    const glm::vec3& a,
    const glm::vec3& b,
    const glm::vec3& c,
    glm::vec3& closest,
    glm::vec3& bary) noexcept {
    const glm::vec3 ab = b - a;
    const glm::vec3 ac = c - a;
    if (glm::dot(glm::cross(ab, ac), glm::cross(ab, ac)) <= kEpsilon) {
        return false;
    }

    const glm::vec3 ap = p - a;
    const float d1 = glm::dot(ab, ap);
    const float d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        closest = a;
        bary = {1.0f, 0.0f, 0.0f};
        return true;
    }

    const glm::vec3 bp = p - b;
    const float d3 = glm::dot(ab, bp);
    const float d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        closest = b;
        bary = {0.0f, 1.0f, 0.0f};
        return true;
    }

    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        closest = a + v * ab;
        bary = {1.0f - v, v, 0.0f};
        return true;
    }

    const glm::vec3 cp = p - c;
    const float d5 = glm::dot(ab, cp);
    const float d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        closest = c;
        bary = {0.0f, 0.0f, 1.0f};
        return true;
    }

    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        closest = a + w * ac;
        bary = {1.0f - w, 0.0f, w};
        return true;
    }

    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        closest = b + w * (c - b);
        bary = {0.0f, 1.0f - w, w};
        return true;
    }

    const float denominator = va + vb + vc;
    if (!std::isfinite(denominator) || std::abs(denominator) <= kEpsilon) {
        return false;
    }
    const float inverse = 1.0f / denominator;
    const float v = vb * inverse;
    const float w = vc * inverse;
    const float u = 1.0f - v - w;
    closest = u * a + v * b + w * c;
    bary = {u, v, w};
    return true;
}

class TriangleBvh {
public:
    bool build(const MeshData& mesh, std::uint32_t leafSize, std::uint32_t& degenerateCount,\n               std::span<const SurfaceRegionId> triangleRegions = {}) {
        mesh_ = &mesh;
        leafSize_ = std::max(1U, leafSize);
        triangles_.clear();
        nodes_.clear();
        order_.clear();

        const std::size_t triangleCount = mesh.indices.size() / 3U;
        triangles_.reserve(triangleCount);
        for (std::size_t i = 0; i < triangleCount; ++i) {
            const auto i0 = mesh.indices[i * 3U];
            const auto i1 = mesh.indices[i * 3U + 1U];
            const auto i2 = mesh.indices[i * 3U + 2U];
            const glm::vec3& a = mesh.positions[i0];
            const glm::vec3& b = mesh.positions[i1];
            const glm::vec3& c = mesh.positions[i2];
            const glm::vec3 cross = glm::cross(b - a, c - a);
            const float area2 = glm::dot(cross, cross);
            if (!std::isfinite(area2) || area2 <= kEpsilon) {
                ++degenerateCount;
                continue;
            }

            Triangle triangle;
            triangle.index = static_cast<std::uint32_t>(i);
            triangle.regionId = triangleRegions.empty() ? 0U : triangleRegions[i];
            triangle.vertex = {i0, i1, i2};
            triangle.bounds.expand(a);
            triangle.bounds.expand(b);
            triangle.bounds.expand(c);
            triangle.centroid = (a + b + c) / 3.0f;
            triangle.geometricNormal = safeNormalize(cross, {0.0f, 0.0f, 1.0f});
            triangles_.push_back(triangle);
        }

        if (triangles_.empty()) {
            return false;
        }
        order_.resize(triangles_.size());
        std::iota(order_.begin(), order_.end(), 0U);
        nodes_.reserve(triangles_.size() * 2U);
        buildNode(0U, static_cast<std::uint32_t>(order_.size()));
        return true;
    }

    [[nodiscard]] ClosestPoint query(
        const glm::vec3& point,
        float maxDistance,
        SurfaceRegionId targetRegion = 0,
        std::span<const SurfaceRegionCompatibility> compatibility = {},
        bool constrainRegion = false,
        std::uint32_t* rejectedByRegion = nullptr) const {
        ClosestPoint best;
        best.distanceSquared = maxDistance * maxDistance;
        if (nodes_.empty()) {
            return best;
        }

        // Median splitting bounds tree depth to at most 32 for uint32-indexed triangles.
        // A fixed stack avoids a heap allocation for every texel query.
        std::array<std::uint32_t, 64> stack{};
        std::size_t stackSize = 0;
        stack[stackSize++] = 0U;

        while (stackSize > 0U) {
            const std::uint32_t nodeIndex = stack[--stackSize];
            const BvhNode& node = nodes_[nodeIndex];
            if (distanceSquaredToAabb(point, node.bounds) > best.distanceSquared) {
                continue;
            }

            if (node.leaf) {
                for (std::uint32_t i = 0; i < node.count; ++i) {
                    const Triangle& triangle = triangles_[order_[node.first + i]];
                    if (constrainRegion) {
                        const bool allowed = std::any_of(
                            compatibility.begin(), compatibility.end(),
                            [&triangle, targetRegion](const SurfaceRegionCompatibility& pair) {
                                return pair.targetRegionId == targetRegion &&
                                       pair.sourceRegionId == triangle.regionId;
                            });
                        if (!allowed) {
                            if (rejectedByRegion) ++(*rejectedByRegion);
                            continue;
                        }
                    }
                    const auto& a = mesh_->positions[triangle.vertex[0]];
                    const auto& b = mesh_->positions[triangle.vertex[1]];
                    const auto& c = mesh_->positions[triangle.vertex[2]];
                    glm::vec3 candidate;
                    glm::vec3 bary;
                    if (!closestPointOnTriangle(point, a, b, c, candidate, bary)) {
                        continue;
                    }
                    const glm::vec3 delta = point - candidate;
                    const float d2 = glm::dot(delta, delta);
                    if ((!best.found && d2 <= best.distanceSquared) ||
                        (best.found && (d2 < best.distanceSquared ||
                         (d2 == best.distanceSquared && triangle.index < best.triangleIndex)))) {
                        best.found = true;
                        best.distanceSquared = d2;
                        best.position = candidate;
                        best.barycentric = bary;
                        best.triangleIndex = triangle.index;
                        best.normal = triangle.geometricNormal;
                    }
                }
            } else {
                const float leftDistance = distanceSquaredToAabb(point, nodes_[node.left].bounds);
                const float rightDistance = distanceSquaredToAabb(point, nodes_[node.right].bounds);
                // LIFO: push farther child first so the nearer child is visited first.
                if (leftDistance < rightDistance) {
                    stack[stackSize++] = node.right;
                    stack[stackSize++] = node.left;
                } else {
                    stack[stackSize++] = node.left;
                    stack[stackSize++] = node.right;
                }
            }
        }
        return best;
    }


private:
    std::uint32_t buildNode(std::uint32_t first, std::uint32_t count) {
        const std::uint32_t nodeIndex = static_cast<std::uint32_t>(nodes_.size());
        nodes_.push_back({});
        Aabb bounds;
        Aabb centroidBounds;
        for (std::uint32_t i = 0; i < count; ++i) {
            const Triangle& triangle = triangles_[order_[first + i]];
            bounds.expand(triangle.bounds);
            centroidBounds.expand(triangle.centroid);
        }
        nodes_[nodeIndex].bounds = bounds;

        if (count <= leafSize_) {
            nodes_[nodeIndex].first = first;
            nodes_[nodeIndex].count = count;
            nodes_[nodeIndex].leaf = true;
            return nodeIndex;
        }

        const glm::vec3 extent = centroidBounds.max - centroidBounds.min;
        std::uint32_t axis = 0;
        if (extent.y > extent.x && extent.y >= extent.z) axis = 1;
        else if (extent.z > extent.x && extent.z > extent.y) axis = 2;

        const std::uint32_t middle = first + count / 2U;
        std::nth_element(order_.begin() + first, order_.begin() + middle,
                         order_.begin() + first + count,
            [this, axis](std::uint32_t lhs, std::uint32_t rhs) {
                return triangles_[lhs].centroid[axis] < triangles_[rhs].centroid[axis];
            });

        const std::uint32_t left = buildNode(first, middle - first);
        const std::uint32_t right = buildNode(middle, first + count - middle);
        nodes_[nodeIndex].left = left;
        nodes_[nodeIndex].right = right;
        nodes_[nodeIndex].leaf = false;
        return nodeIndex;
    }

    const MeshData* mesh_ = nullptr;
    std::uint32_t leafSize_ = 8;
    std::vector<Triangle> triangles_;
    std::vector<std::uint32_t> order_;
    std::vector<BvhNode> nodes_;
};

[[nodiscard]] bool validMesh(const MeshData& mesh, std::string& error) {
    if (mesh.positions.empty()) {
        error = "Mesh has no positions.";
        return false;
    }
    if (mesh.indices.empty() || mesh.indices.size() % 3U != 0U) {
        error = "Mesh indices must contain a non-empty triangle list.";
        return false;
    }
    for (const auto& p : mesh.positions) {
        if (!finiteVec3(p)) {
            error = "Mesh contains non-finite vertex positions.";
            return false;
        }
    }
    for (const auto& n : mesh.normals) {
        if (!finiteVec3(n)) {
            error = "Mesh contains non-finite vertex normals.";
            return false;
        }
    }
    for (const auto index : mesh.indices) {
        if (index >= mesh.positions.size()) {
            error = "Mesh contains an out-of-range vertex index.";
            return false;
        }
    }
    if (!mesh.normals.empty() && mesh.normals.size() != mesh.positions.size()) {
        error = "If present, vertex normals must match the position count.";
        return false;
    }
    return true;
}

[[nodiscard]] glm::vec3 interpolateNormal(
    const MeshData& mesh,
    std::uint32_t triangleIndex,
    const glm::vec3& barycentric,
    const glm::vec3& fallback) noexcept {
    if (mesh.normals.size() != mesh.positions.size()) {
        return fallback;
    }
    const std::size_t offset = static_cast<std::size_t>(triangleIndex) * 3U;
    const auto i0 = mesh.indices[offset];
    const auto i1 = mesh.indices[offset + 1U];
    const auto i2 = mesh.indices[offset + 2U];
    const glm::vec3 interpolated =
        barycentric.x * mesh.normals[i0] +
        barycentric.y * mesh.normals[i1] +
        barycentric.z * mesh.normals[i2];
    return safeNormalize(interpolated, fallback);
}

} // namespace

SurfaceMappingReport SurfaceMapper::mapUvSamples(
    const MeshData& sourceMesh,
    const MeshData& targetMesh,
    std::span<const UvRasterizedTexel> targetSamples,
    const SurfaceMappingOptions& options) {
    SurfaceMappingReport report;

    if (!std::isfinite(options.maximumDistance) || options.maximumDistance <= 0.0f) {
        report.errors.emplace_back("Maximum mapping distance must be finite and greater than zero.");
        return report;
    }
    if (!std::isfinite(options.minimumNormalAgreement) ||
        options.minimumNormalAgreement < -1.0f || options.minimumNormalAgreement > 1.0f) {
        report.errors.emplace_back("Minimum normal agreement must be in [-1, 1].");
        return report;
    }

    std::string error;
    if (!validMesh(sourceMesh, error)) {
        report.errors.emplace_back("Source mesh: " + error);
        return report;
    }
    if (!validMesh(targetMesh, error)) {
        report.errors.emplace_back("Target mesh: " + error);
        return report;
    }
    if (targetSamples.empty()) {
        report.errors.emplace_back("Target UV sample list is empty.");
        return report;
    }

    if (options.requireRegionConstraints) {
        const std::size_t sourceTriangleCount = sourceMesh.indices.size() / 3U;
        if (options.sourceTriangleRegionIds.size() != sourceTriangleCount) {
            report.errors.emplace_back("Region-constrained mapping requires one source region ID per source triangle.");
            return report;
        }
        if (options.targetSampleRegionIds.size() != targetSamples.size()) {
            report.errors.emplace_back("Region-constrained mapping requires one target region ID per target sample.");
            return report;
        }
        if (options.compatibleRegions.empty()) {
            report.errors.emplace_back("Region-constrained mapping requires an explicit non-empty region compatibility allow-list.");
            return report;
        }
        for (const auto region : options.sourceTriangleRegionIds) {
            if (region == 0U) {
                report.errors.emplace_back("Source triangle region IDs must be non-zero.");
                return report;
            }
        }
        for (const auto region : options.targetSampleRegionIds) {
            if (region == 0U) {
                report.errors.emplace_back("Target sample region IDs must be non-zero.");
                return report;
            }
        }
        for (const auto& pair : options.compatibleRegions) {
            if (pair.targetRegionId == 0U || pair.sourceRegionId == 0U) {
                report.errors.emplace_back("Region compatibility entries must use non-zero region IDs.");
                return report;
            }
        }
    }

    TriangleBvh bvh;
    if (!bvh.build(sourceMesh, options.leafTriangleCount, report.degenerateSourceTriangleCount,
                   options.requireRegionConstraints ? options.sourceTriangleRegionIds : std::span<const SurfaceRegionId>{})) {
        report.errors.emplace_back("Source mesh has no non-degenerate triangles.");
        return report;
    }

    report.samples.reserve(targetSamples.size());
    for (std::size_t sampleIndex = 0; sampleIndex < targetSamples.size(); ++sampleIndex) {
        const auto& targetSample = targetSamples[sampleIndex];
        SurfaceMappingSample mapped;
        mapped.targetX = targetSample.x;
        mapped.targetY = targetSample.y;
        mapped.targetTriangleIndex = targetSample.targetTriangleIndex;
        mapped.requestedRegionId = options.requireRegionConstraints ? options.targetSampleRegionIds[sampleIndex] : 0U;
        mapped.targetBarycentric = targetSample.targetBarycentric;

        const std::size_t targetOffset =
            static_cast<std::size_t>(targetSample.targetTriangleIndex) * 3U;
        if (targetOffset + 2U >= targetMesh.indices.size()) {
            report.errors.emplace_back("A target UV sample references an invalid target triangle.");
            return report;
        }

        const float barySum = targetSample.targetBarycentric.x +
                              targetSample.targetBarycentric.y +
                              targetSample.targetBarycentric.z;
        if (!std::isfinite(barySum) || std::abs(barySum - 1.0f) > 1.0e-3f ||
            targetSample.targetBarycentric.x < -1.0e-3f ||
            targetSample.targetBarycentric.y < -1.0e-3f ||
            targetSample.targetBarycentric.z < -1.0e-3f) {
            report.errors.emplace_back("A target UV sample contains invalid barycentric coordinates.");
            return report;
        }

        const auto i0 = targetMesh.indices[targetOffset];
        const auto i1 = targetMesh.indices[targetOffset + 1U];
        const auto i2 = targetMesh.indices[targetOffset + 2U];
        const glm::vec3& a = targetMesh.positions[i0];
        const glm::vec3& b = targetMesh.positions[i1];
        const glm::vec3& c = targetMesh.positions[i2];
        const glm::vec3 targetPosition =
            targetSample.targetBarycentric.x * a +
            targetSample.targetBarycentric.y * b +
            targetSample.targetBarycentric.z * c;
        const glm::vec3 targetGeometricNormal =
            safeNormalize(glm::cross(b - a, c - a), {0.0f, 0.0f, 1.0f});
        const glm::vec3 targetNormal = interpolateNormal(
            targetMesh, targetSample.targetTriangleIndex,
            targetSample.targetBarycentric, targetGeometricNormal);

        const ClosestPoint closest = bvh.query(
            targetPosition, options.maximumDistance, mapped.requestedRegionId,
            options.compatibleRegions, options.requireRegionConstraints,
            &report.rejectedByRegionCount);
        if (!closest.found) {
            ++report.unmappedSampleCount;
            ++report.rejectedByDistanceCount;
            report.samples.push_back(mapped);
            continue;
        }

        const glm::vec3 sourceNormal = interpolateNormal(
            sourceMesh, closest.triangleIndex, closest.barycentric, closest.normal);
        const float normalAgreement = glm::clamp(glm::dot(targetNormal, sourceNormal), -1.0f, 1.0f);
        if (normalAgreement < options.minimumNormalAgreement) {
            ++report.unmappedSampleCount;
            ++report.rejectedByNormalCount;
            report.samples.push_back(mapped);
            continue;
        }

        const float distance = std::sqrt(closest.distanceSquared);
        const float distanceConfidence = std::clamp(1.0f - distance / options.maximumDistance, 0.0f, 1.0f);
        const float normalConfidence = std::clamp(
            (normalAgreement - options.minimumNormalAgreement) /
                std::max(1.0e-6f, 1.0f - options.minimumNormalAgreement),
            0.0f, 1.0f);
        mapped.sourceTriangleIndex = closest.triangleIndex;
        mapped.matchedRegionId = options.requireRegionConstraints ? options.sourceTriangleRegionIds[closest.triangleIndex] : 0U;
        mapped.sourceBarycentric = closest.barycentric;
        mapped.sourcePosition = closest.position;
        mapped.sourceNormal = sourceNormal;
        mapped.distance = distance;
        mapped.normalAgreement = normalAgreement;
        mapped.confidence = distanceConfidence * normalConfidence;
        mapped.mapped = true;

        ++report.mappedSampleCount;
        report.samples.push_back(mapped);
    }

    report.valid = report.errors.empty();
    report.complete = report.valid && report.unmappedSampleCount == 0U;
    return report;
}

} // namespace uvw::asset
