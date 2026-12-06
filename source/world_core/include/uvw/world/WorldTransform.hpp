#pragma once

#include <uvw/world/WorldPosition.hpp>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace uvw::world {

struct WorldTransform {
    WorldPosition position{};
    glm::dquat rotation{1.0, 0.0, 0.0, 0.0};
    glm::dvec3 scale{1.0};

    [[nodiscard]] bool isFinite() const noexcept;
    [[nodiscard]] bool normalizeRotation() noexcept;
    [[nodiscard]] bool isValid() const noexcept;
};

} // namespace uvw::world
