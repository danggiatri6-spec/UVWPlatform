#include <uvw/overte/OvertePlayerSessionRegistry.hpp>

#include <catch2/catch_test_macros.hpp>

using namespace uvw::overte;

namespace {
PlayerId player(std::uint64_t value) {
    return {0x1234000000000000ULL, value};
}

OverteSessionId session(std::uint8_t value) {
    OverteSessionId id{};
    id.bytes[6] = 0x40;
    id.bytes[8] = 0x80;
    id.bytes[15] = value;
    return id;
}
} // namespace

TEST_CASE("Player identity binds one-to-one to a non-null Overte session") {
    OvertePlayerSessionRegistry registry;
    const auto playerId = player(1);
    const auto sessionId = session(1);

    const auto result = registry.bind(playerId, sessionId);
    REQUIRE(result.status == SessionBindStatus::Bound);
    REQUIRE(result.generation != 0);
    REQUIRE(registry.size() == 1);
    REQUIRE(registry.findByPlayer(playerId)->sessionId == sessionId);
    REQUIRE(registry.findPlayerBySession(sessionId) == playerId);
}

TEST_CASE("Null player and local-avatar null session sentinel are rejected") {
    OvertePlayerSessionRegistry registry;
    REQUIRE(registry.bind({}, session(1)).status == SessionBindStatus::NullPlayerId);
    REQUIRE(registry.bind(player(1), {}).status == SessionBindStatus::NullSessionId);
    REQUIRE(registry.size() == 0);
}

TEST_CASE("An Overte session cannot be claimed by two UVW players") {
    OvertePlayerSessionRegistry registry;
    const auto sessionId = session(7);
    REQUIRE(registry.bind(player(1), sessionId).status == SessionBindStatus::Bound);
    REQUIRE(registry.bind(player(2), sessionId).status ==
        SessionBindStatus::SessionOwnedByAnotherPlayer);
    REQUIRE(registry.findPlayerBySession(sessionId) == player(1));
    REQUIRE(registry.size() == 1);
}

TEST_CASE("Rebinding a player invalidates the old session and stale disconnect token") {
    OvertePlayerSessionRegistry registry;
    const auto playerId = player(3);
    const auto oldSession = session(3);
    const auto newSession = session(4);

    const auto first = registry.bind(playerId, oldSession);
    const auto second = registry.bind(playerId, newSession);
    REQUIRE(second.status == SessionBindStatus::Rebound);
    REQUIRE(second.replacedSession == oldSession);
    REQUIRE(second.generation != first.generation);
    REQUIRE_FALSE(registry.findPlayerBySession(oldSession).has_value());
    REQUIRE(registry.findPlayerBySession(newSession) == playerId);
    REQUIRE_FALSE(registry.unbind(playerId, first.generation));
    REQUIRE(registry.findByPlayer(playerId)->sessionId == newSession);
    REQUIRE(registry.unbind(playerId, second.generation));
    REQUIRE(registry.size() == 0);
}

TEST_CASE("Binding the same player and session is idempotent") {
    OvertePlayerSessionRegistry registry;
    const auto playerId = player(5);
    const auto sessionId = session(5);

    const auto first = registry.bind(playerId, sessionId);
    const auto second = registry.bind(playerId, sessionId);
    REQUIRE(second.status == SessionBindStatus::AlreadyBound);
    REQUIRE(second.generation == first.generation);
    REQUIRE(registry.size() == 1);
}

TEST_CASE("Disconnect with a stale generation cannot remove a newer binding") {
    OvertePlayerSessionRegistry registry;
    const auto playerId = player(6);
    const auto first = registry.bind(playerId, session(6));
    const auto second = registry.bind(playerId, session(7));

    REQUIRE_FALSE(registry.unbind(playerId, first.generation));
    REQUIRE(registry.findByPlayer(playerId)->generation == second.generation);
    REQUIRE(registry.findPlayerBySession(session(7)) == playerId);
}
