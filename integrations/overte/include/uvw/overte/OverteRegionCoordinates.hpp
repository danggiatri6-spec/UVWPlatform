#pragma once

#include <optional>

#include <glm/vec3.hpp>

#include <uvw/world/WorldPosition.hpp>

namespace uvw::overte {

// Converts the platform's large-world position into the finite, single-precision
// coordinate space used by the current Overte EntityTree/Octree and Bullet path.
// The caller supplies the allowed region radius and float precision budget.
[[nodiscard]] std::optional<glm::vec3> toOverteLocalPosition(
    const world::WorldPosition& position,
    const world::WorldPosition& regionOrigin,
    double maxDistance,
    double maxFloatError = 0.001) noexcept;

// Reconstructs a platform WorldPosition from an Overte region-local position.
// The region origin remains the authoritative large-world anchor.
[[nodiscard]] std::optional<world::WorldPosition> fromOverteLocalPosition(
    const glm::vec3& localPosition,
    const world::WorldPosition& regionOrigin,
    double maxDistance) noexcept;

} // namespace uvw::overte
