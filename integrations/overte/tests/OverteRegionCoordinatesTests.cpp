#include <uvw/overte/OverteRegionCoordinates.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <glm/geometric.hpp>

#include <cmath>
#include <cstdint>
#include <limits>

using uvw::overte::fromOverteLocalPosition;
using uvw::overte::toOverteLocalPosition;
using uvw::world::WorldPosition;

TEST_CASE("Overte region coordinates preserve local offsets at huge world cells") {
    constexpr std::int64_t cell = 9007199254740993LL;
    const WorldPosition origin{{cell, -cell, cell}, {12.0, -30.0, 48.0}};
    const WorldPosition position{{cell + 1, -cell, cell}, {-100.0, -20.0, 60.0}};

    const auto local = toOverteLocalPosition(position, origin, 512.0);
    REQUIRE(local.has_value());
    REQUIRE(local->x == Catch::Approx(144.0f));
    REQUIRE(local->y == Catch::Approx(10.0f));
    REQUIRE(local->z == Catch::Approx(12.0f));

    const auto world = fromOverteLocalPosition(*local, origin, 512.0);
    REQUIRE(world.has_value());
    const auto roundTrip = world->relativeTo(position, 1.0);
    REQUIRE(roundTrip.has_value());
    REQUIRE(glm::length(*roundTrip) <= 0.001);
}

TEST_CASE("Overte region conversion rejects positions outside the region bound") {
    const WorldPosition origin{{0, 0, 0}, {0.0, 0.0, 0.0}};
    const WorldPosition distant{{3, 0, 0}, {0.0, 0.0, 0.0}};

    REQUIRE_FALSE(toOverteLocalPosition(distant, origin, 512.0).has_value());
}

TEST_CASE("Overte region conversion enforces the requested float precision budget") {
    const WorldPosition origin{{0, 0, 0}, {0.0, 0.0, 0.0}};
    const WorldPosition position{{391, 0, 0}, {-95.9, 0.0, 0.0}}; // 100000.1m from origin

    REQUIRE_FALSE(toOverteLocalPosition(position, origin, 200000.0, 0.001).has_value());
    REQUIRE(toOverteLocalPosition(position, origin, 200000.0, 1.0).has_value());
}


TEST_CASE("Overte reverse coordinate conversion enforces region radius") {
    const WorldPosition origin{{0, 0, 0}, {0.0, 0.0, 0.0}};
    REQUIRE_FALSE(fromOverteLocalPosition(glm::vec3(600.0f, 0.0f, 0.0f), origin, 512.0).has_value());
    REQUIRE(fromOverteLocalPosition(glm::vec3(500.0f, 0.0f, 0.0f), origin, 512.0).has_value());
}

TEST_CASE("Overte region conversion rejects invalid inputs transactionally") {
    const WorldPosition origin{{0, 0, 0}, {0.0, 0.0, 0.0}};
    WorldPosition nonCanonical{{0, 0, 0}, {128.0, 0.0, 0.0}};
    const auto invalid = toOverteLocalPosition(nonCanonical, origin, 512.0);
    REQUIRE_FALSE(invalid.has_value());

    const auto nanPosition = fromOverteLocalPosition(
        glm::vec3(std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f), origin, 512.0);
    REQUIRE_FALSE(nanPosition.has_value());

    const auto invalidOrigin = fromOverteLocalPosition(
        glm::vec3(1.0f), nonCanonical, 512.0);
    REQUIRE_FALSE(invalidOrigin.has_value());
}
