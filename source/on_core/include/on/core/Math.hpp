#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
namespace on::core::math {
using Vec2=glm::vec2; using Vec3=glm::vec3; using Vec4=glm::vec4; using DVec3=glm::dvec3;
using Quat=glm::quat; using Mat3=glm::mat3; using Mat4=glm::mat4; using DMat4=glm::dmat4;
// Serialized quaternion order is x, y, z, w. Never dump glm::quat memory directly.
struct QuaternionXYZW final { float x{0.0F}; float y{0.0F}; float z{0.0F}; float w{1.0F}; };
[[nodiscard]] inline QuaternionXYZW toXYZW(const Quat& value) noexcept {
    return {value.x,value.y,value.z,value.w};
}
[[nodiscard]] inline Quat fromXYZW(const QuaternionXYZW& value) noexcept {
    return Quat{value.w,value.x,value.y,value.z};
}
} // namespace on::core::math
