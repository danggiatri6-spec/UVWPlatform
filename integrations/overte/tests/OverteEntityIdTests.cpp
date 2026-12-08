#include <uvw/overte/OverteEntityId.hpp>

#include <catch2/catch_test_macros.hpp>

using uvw::overte::fromOverteEntityUuidBytes;
using uvw::overte::toOverteEntityUuidBytes;
using uvw::world::WorldEntityId;

TEST_CASE("WorldEntityId maps to Overte RFC 4122 bytes in network byte order") {
    const WorldEntityId id{0x0011223344556677ULL, 0x8899aabbccddeeffULL};
    const auto bytes = toOverteEntityUuidBytes(id);

    REQUIRE((bytes == uvw::overte::OverteEntityUuidBytes{
        0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
        0x88, 0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff
    }));
    REQUIRE(fromOverteEntityUuidBytes(bytes) == id);
}

TEST_CASE("Null WorldEntityId maps to and from the null Overte UUID") {
    const WorldEntityId nullId{};
    const auto bytes = toOverteEntityUuidBytes(nullId);

    REQUIRE((bytes == uvw::overte::OverteEntityUuidBytes{}));
    REQUIRE(fromOverteEntityUuidBytes(bytes).isNull());
}

TEST_CASE("Overte UUID bytes round trip arbitrary 128-bit entity identities") {
    const WorldEntityId id{0xfedcba9876543210ULL, 0x0123456789abcdefULL};
    REQUIRE(fromOverteEntityUuidBytes(toOverteEntityUuidBytes(id)) == id);
}
