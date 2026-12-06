#include <uvw/overte/OverteRegionCoordinates.hpp>

#include <cmath>
#include <glm/geometric.hpp>

namespace uvw::overte {

std::optional<glm::vec3> toOverteLocalPosition(
    const world::WorldPosition& position,
    const world::WorldPosition& regionOrigin,
    double maxDistance,
    double maxFloatError) noexcept {
    if (!position.isCanonical() || !regionOrigin.isCanonical() ||
        !std::isfinite(maxDistance) || maxDistance < 0.0 ||
        !std::isfinite(maxFloatError) || maxFloatError < 0.0) {
        return std::nullopt;
    }

    const auto relative = position.relativeTo(regionOrigin, maxDistance);
    if (!relative) {
        return std::nullopt;
    }

    const glm::vec3 local(
        static_cast<float>(relative->x),
        static_cast<float>(relative->y),
        static_cast<float>(relative->z));

    if (!std::isfinite(local.x) || !std::isfinite(local.y) || !std::isfinite(local.z)) {
        return std::nullopt;
    }

    const glm::dvec3 reconstructed(
        static_cast<double>(local.x),
        static_cast<double>(local.y),
        static_cast<double>(local.z));
    const glm::dvec3 error = reconstructed - *relative;
    if (glm::length(error) > maxFloatError) {
        return std::nullopt;
    }

    return local;
}

std::optional<world::WorldPosition> fromOverteLocalPosition(
    const glm::vec3& localPosition,
    const world::WorldPosition& regionOrigin) noexcept {
    if (!regionOrigin.isCanonical() ||
        !std::isfinite(localPosition.x) ||
        !std::isfinite(localPosition.y) ||
        !std::isfinite(localPosition.z)) {
        return std::nullopt;
    }

    world::WorldPosition result = regionOrigin;
    if (!result.addDelta(glm::dvec3(
            static_cast<double>(localPosition.x),
            static_cast<double>(localPosition.y),
            static_cast<double>(localPosition.z)))) {
        return std::nullopt;
    }
    return result;
}

} // namespace uvw::overte
