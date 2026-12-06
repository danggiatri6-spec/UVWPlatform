#pragma once

#include <compare>
#include <compare>
#include <cstdint>
#include <optional>

#include <glm/vec3.hpp>

namespace uvw::world {

// Large-world position represented as an integer cell plus a bounded local
// offset. This avoids losing local precision as the world grows.
struct WorldCell {
    std::int64_t x{0};
    std::int64_t y{0};
    std::int64_t z{0};

    auto operator<=>(const WorldCell&) const = default;
};

class WorldPosition {
public:
    static constexpr double CellSize = 256.0;
    static constexpr double HalfCellSize = CellSize * 0.5;

    WorldCell cell{};
    glm::dvec3 offset{0.0};

    [[nodiscard]] bool isFinite() const noexcept;
    // Canonical representation: each offset component is in [-128, 128).
    // Returns false and leaves the value unchanged on invalid input/overflow.
    [[nodiscard]] bool normalize() noexcept;
    [[nodiscard]] bool addDelta(const glm::dvec3& delta) noexcept;

    // Returns this - origin in local metres, or nullopt if the result is not
    // representable as a finite double vector / maxDistance is exceeded.
    [[nodiscard]] std::optional<glm::dvec3> relativeTo(
        const WorldPosition& origin,
        double maxDistance = 1.0e9) const noexcept;

    [[nodiscard]] bool isCanonical() const noexcept;
};

} // namespace uvw::world
