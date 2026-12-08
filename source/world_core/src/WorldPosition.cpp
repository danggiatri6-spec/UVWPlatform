#include <uvw/world/WorldPosition.hpp>

#include <cmath>
#include <glm/geometric.hpp>
#include <limits>

namespace uvw::world {
namespace {

bool normalizeAxis(std::int64_t& cell, double& offset) noexcept {
    if (!std::isfinite(offset)) {
        return false;
    }

    const long double shifted =
        (static_cast<long double>(offset) + static_cast<long double>(WorldPosition::HalfCellSize)) /
        static_cast<long double>(WorldPosition::CellSize);
    const long double cellDelta = std::floor(shifted);

    // Use an exclusive +2^63 bound: MSVC long double has double precision,
    // so INT64_MAX rounds up to +2^63 when converted to long double.
    const long double minCellDelta = -std::ldexp(1.0L, 63);
    const long double maxCellDeltaExclusive = std::ldexp(1.0L, 63);
    if (cellDelta < minCellDelta || cellDelta >= maxCellDeltaExclusive) {
        return false;
    }

    const auto delta = static_cast<std::int64_t>(cellDelta);
    if ((delta > 0 && cell > std::numeric_limits<std::int64_t>::max() - delta) ||
        (delta < 0 && cell < std::numeric_limits<std::int64_t>::min() - delta)) {
        return false;
    }

    const long double normalizedOffset =
        static_cast<long double>(offset) -
        static_cast<long double>(delta) * static_cast<long double>(WorldPosition::CellSize);
    const double result = static_cast<double>(normalizedOffset);
    if (!std::isfinite(result)) {
        return false;
    }

    cell += delta;
    offset = result;

    // Correct only floating-point boundary drift; avoid a second unbounded loop.
    if (offset >= WorldPosition::HalfCellSize) {
        if (cell == std::numeric_limits<std::int64_t>::max()) return false;
        ++cell;
        offset -= WorldPosition::CellSize;
    } else if (offset < -WorldPosition::HalfCellSize) {
        if (cell == std::numeric_limits<std::int64_t>::min()) return false;
        --cell;
        offset += WorldPosition::CellSize;
    }

    return offset >= -WorldPosition::HalfCellSize &&
           offset < WorldPosition::HalfCellSize;
}

} // namespace

bool WorldPosition::isFinite() const noexcept {
    return std::isfinite(offset.x) && std::isfinite(offset.y) && std::isfinite(offset.z);
}

bool WorldPosition::normalize() noexcept {
    if (!isFinite()) return false;

    WorldPosition candidate = *this;
    if (!normalizeAxis(candidate.cell.x, candidate.offset.x) ||
        !normalizeAxis(candidate.cell.y, candidate.offset.y) ||
        !normalizeAxis(candidate.cell.z, candidate.offset.z)) {
        return false;
    }
    *this = candidate;
    return true;
}

bool WorldPosition::addDelta(const glm::dvec3& delta) noexcept {
    if (!std::isfinite(delta.x) || !std::isfinite(delta.y) || !std::isfinite(delta.z)) {
        return false;
    }
    WorldPosition candidate = *this;
    candidate.offset += delta;
    if (!candidate.normalize()) return false;
    *this = candidate;
    return true;
}

std::optional<glm::dvec3> WorldPosition::relativeTo(
    const WorldPosition& origin, double maxDistance) const noexcept {
    if (!isFinite() || !origin.isFinite() || !std::isfinite(maxDistance) || maxDistance < 0.0) {
        return std::nullopt;
    }

    // Subtract the integer cell coordinates before converting to floating point.
    // On MSVC, long double has double precision; converting two large absolute
    // int64 cell coordinates first would erase small nearby differences.
    const auto checkedCellDelta = [](std::int64_t a, std::int64_t b,
                                     std::int64_t& delta) noexcept {
        if ((b > 0 && a < std::numeric_limits<std::int64_t>::min() + b) ||
            (b < 0 && a > std::numeric_limits<std::int64_t>::max() + b)) {
            return false;
        }
        delta = a - b;
        return true;
    };

    std::int64_t cellDeltaX = 0;
    std::int64_t cellDeltaY = 0;
    std::int64_t cellDeltaZ = 0;
    if (!checkedCellDelta(cell.x, origin.cell.x, cellDeltaX) ||
        !checkedCellDelta(cell.y, origin.cell.y, cellDeltaY) ||
        !checkedCellDelta(cell.z, origin.cell.z, cellDeltaZ)) {
        return std::nullopt;
    }

    const long double cellLimit =
        static_cast<long double>(maxDistance) / static_cast<long double>(CellSize) + 1.0L;
    if (std::abs(static_cast<long double>(cellDeltaX)) > cellLimit ||
        std::abs(static_cast<long double>(cellDeltaY)) > cellLimit ||
        std::abs(static_cast<long double>(cellDeltaZ)) > cellLimit) {
        return std::nullopt;
    }

    const auto axisDelta = [](std::int64_t cellDelta, double aOffset,
                              double bOffset) -> long double {
        return static_cast<long double>(cellDelta) * static_cast<long double>(CellSize) +
               static_cast<long double>(aOffset) - static_cast<long double>(bOffset);
    };

    const long double dx = axisDelta(cellDeltaX, offset.x, origin.offset.x);
    const long double dy = axisDelta(cellDeltaY, offset.y, origin.offset.y);
    const long double dz = axisDelta(cellDeltaZ, offset.z, origin.offset.z);
    const long double limit = static_cast<long double>(maxDistance);
    if (std::abs(dx) > limit || std::abs(dy) > limit || std::abs(dz) > limit) {
        return std::nullopt;
    }

    const glm::dvec3 result(
        static_cast<double>(dx), static_cast<double>(dy), static_cast<double>(dz));
    if (!std::isfinite(result.x) || !std::isfinite(result.y) || !std::isfinite(result.z)) {
        return std::nullopt;
    }
    if (glm::length(result) > maxDistance) return std::nullopt;
    return result;
}

bool WorldPosition::isCanonical() const noexcept {
    return isFinite() &&
           offset.x >= -HalfCellSize && offset.x < HalfCellSize &&
           offset.y >= -HalfCellSize && offset.y < HalfCellSize &&
           offset.z >= -HalfCellSize && offset.z < HalfCellSize;
}

} // namespace uvw::world
