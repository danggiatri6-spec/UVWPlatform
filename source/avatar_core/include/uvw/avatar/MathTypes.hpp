#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace uvw::avatar {

/**
 * UVW Avatar Coordinate & Math Specification:
 * - Right-handed coordinate system, +Y Up, +Z Avatar Forward, +X Avatar Left (-X Right).
 * - Units: meters (m) for translation, radians (rad) for angles.
 * - Root origin: (0, 0, 0) on the ground plane (Y = 0 at feet soles in canonical bind pose).
 * - Canonical bone local axes: Spine/Head align +Y up, +Z forward, +X left;
 *   Left arm extends along +X, Right arm along -X, Legs along -Y.
 * - Joint rotation direction: right-hand rule around positive local axes.
 * - Matrix layout: column-major glm::mat4, column-vector convention (v' = M * v).
 * - Local Transform matrix: M_local = T * R * S.
 */

/// Explicit serialized quaternion format (x, y, z, w).
/// .uvwa and external formats must NEVER dump raw glm::quat memory directly.
struct QuatXYZW {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

/// Convert glm::quat to explicit (x, y, z, w) serialized form.
[[nodiscard]] QuatXYZW toQuatXYZW(const glm::quat& q) noexcept;

/// Construct glm::quat from explicit (x, y, z, w) serialized form.
[[nodiscard]] glm::quat fromQuatXYZW(const QuatXYZW& q, bool normalizeResult = true) noexcept;

/// Local or model-space TRS transform.
struct Transform {
    glm::vec3 translation{0.0f, 0.0f, 0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f}; // Identity: (w=1, x=0, y=0, z=0)
    glm::vec3 scale{1.0f, 1.0f, 1.0f};

    /// Returns M = T * R * S (column-major, column-vector convention).
    [[nodiscard]] glm::mat4 toMatrix() const noexcept;

    /// Composes parent * child in TRS space (applies child, then parent).
    [[nodiscard]] static Transform compose(const Transform& parent, const Transform& child) noexcept;

    /// Inverse transform (adapted from Overte AnimPose::inverse, Apache-2.0).
    [[nodiscard]] Transform inverse() const noexcept;

    /// Mirrors transform across the X axis without negative scale (adapted from Overte AnimPose::mirror, Apache-2.0).
    [[nodiscard]] Transform mirrorX() const noexcept;

    /// Blends from a (alpha=0) to b (alpha=1) using linear T/S and shortest-arc SLERP (adapted from Overte AnimPose::blend, Apache-2.0).
    [[nodiscard]] static Transform blend(const Transform& a, const Transform& b, float alpha) noexcept;

    [[nodiscard]] bool isFinite() const noexcept;
    [[nodiscard]] bool hasValidScale(float minAbs = 1e-6f) const noexcept;
    [[nodiscard]] bool isValidRotation(float minLen = 1e-6f) const noexcept;
};

} // namespace uvw::avatar
