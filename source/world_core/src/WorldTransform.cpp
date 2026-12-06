#include <uvw/world/WorldTransform.hpp>

#include <cmath>
#include <glm/geometric.hpp>

namespace uvw::world {

bool WorldTransform::isFinite() const noexcept {
    return position.isFinite() &&
           std::isfinite(rotation.w) && std::isfinite(rotation.x) &&
           std::isfinite(rotation.y) && std::isfinite(rotation.z) &&
           std::isfinite(scale.x) && std::isfinite(scale.y) && std::isfinite(scale.z);
}

bool WorldTransform::normalizeRotation() noexcept {
    if (!isFinite()) return false;
    const double lengthSquared = glm::dot(rotation, rotation);
    if (!std::isfinite(lengthSquared) || lengthSquared <= 1.0e-24) return false;
    rotation = glm::normalize(rotation);
    return true;
}

bool WorldTransform::isValid() const noexcept {
    if (!isFinite() || !position.isCanonical()) return false;
    const double lengthSquared = glm::dot(rotation, rotation);
    if (!std::isfinite(lengthSquared) || std::abs(lengthSquared - 1.0) > 1.0e-6) {
        return false;
    }
    constexpr double minScale = 1.0e-9;
    return std::abs(scale.x) >= minScale &&
           std::abs(scale.y) >= minScale &&
           std::abs(scale.z) >= minScale;
}

} // namespace uvw::world
