/*
 * Portions of Transform::inverse, Transform::mirrorX, and Transform::blend are adapted from:
 * Overte (https://github.com/overte-org/overte)
 * File: libraries/animation/src/AnimPose.cpp
 * Commit: 306d7a9f1aeb2877fec531227adaaa9d0f828dd2
 * Original Copyright (c) 2015 High Fidelity, Inc. All rights reserved.
 * License: Apache License, Version 2.0
 * Modifications: Removed Qt/GLMHelpers dependencies, pure C++20 glm::slerp & safe normalization.
 */
#include "uvw/avatar/MathTypes.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace uvw::avatar {

QuatXYZW toQuatXYZW(const glm::quat& q) noexcept {
    return QuatXYZW{q.x, q.y, q.z, q.w};
}

glm::quat fromQuatXYZW(const QuatXYZW& q, bool normalizeResult) noexcept {
    glm::quat out(q.w, q.x, q.y, q.z);
    if (normalizeResult) {
        const float len = glm::length(out);
        if (len > 1e-8f && std::isfinite(len)) {
            out /= len;
        } else {
            out = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
        }
    }
    return out;
}

glm::mat4 Transform::toMatrix() const noexcept {
    const float qLen = glm::length(rotation);
    const glm::quat qNorm = (qLen > 1e-8f && std::isfinite(qLen))
        ? (rotation / qLen)
        : glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

    const glm::mat4 tMat = glm::translate(glm::mat4(1.0f), translation);
    const glm::mat4 rMat = glm::mat4_cast(qNorm);
    const glm::mat4 sMat = glm::scale(glm::mat4(1.0f), scale);
    return tMat * rMat * sMat;
}

Transform Transform::compose(const Transform& parent, const Transform& child) noexcept {
    Transform result;
    result.scale = parent.scale * child.scale;
    result.rotation = glm::normalize(parent.rotation * child.rotation);
    result.translation = parent.translation + (parent.rotation * (parent.scale * child.translation));
    return result;
}

Transform Transform::inverse() const noexcept {
    const glm::quat invRot = glm::inverse(glm::normalize(rotation));
    const glm::vec3 invScale{
        std::abs(scale.x) > 1e-8f ? (1.0f / scale.x) : 0.0f,
        std::abs(scale.y) > 1e-8f ? (1.0f / scale.y) : 0.0f,
        std::abs(scale.z) > 1e-8f ? (1.0f / scale.z) : 0.0f,
    };
    Transform out;
    out.rotation = invRot;
    out.scale = invScale;
    out.translation = invScale * (invRot * (-translation));
    return out;
}

Transform Transform::mirrorX() const noexcept {
    return Transform{
        glm::vec3{-translation.x, translation.y, translation.z},
        glm::quat{rotation.w, rotation.x, -rotation.y, -rotation.z},
        scale
    };
}

Transform Transform::blend(const Transform& a, const Transform& b, float alpha) noexcept {
    const float t = std::clamp(alpha, 0.0f, 1.0f);
    Transform out;
    out.translation = glm::mix(a.translation, b.translation, t);
    out.scale = glm::mix(a.scale, b.scale, t);
    out.rotation = glm::normalize(glm::slerp(glm::normalize(a.rotation), glm::normalize(b.rotation), t));
    return out;
}

bool Transform::isFinite() const noexcept {
    auto finiteVec3 = [](const glm::vec3& v) {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    };
    return finiteVec3(translation) &&
           finiteVec3(scale) &&
           std::isfinite(rotation.x) && std::isfinite(rotation.y) &&
           std::isfinite(rotation.z) && std::isfinite(rotation.w);
}

bool Transform::hasValidScale(float minAbs) const noexcept {
    return std::abs(scale.x) > minAbs &&
           std::abs(scale.y) > minAbs &&
           std::abs(scale.z) > minAbs;
}

bool Transform::isValidRotation(float minLen) const noexcept {
    const float len = glm::length(rotation);
    return std::isfinite(len) && len > minLen;
}

} // namespace uvw::avatar
