#include <uvw/overte/OverteEntityTreeProjectionPlanner.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <vector>

using namespace uvw::overte;
using namespace uvw::world;

namespace {

WorldEntityRecord makeRecord(std::uint64_t id, double x = 0.0) {
    WorldEntityRecord record;
    record.id = {0, id};
    record.transform.position.offset = {x, 0.0, 0.0};
    return record;
}

OverteEntityProjectionMetadata makeMetadata(std::uint64_t id, int type = 1) {
    return {{0, id}, type, glm::vec3(1.0f)};
}

OverteEntityDescriptor makeDescriptor(std::uint64_t id, double x = 0.0, int type = 1) {
    auto record = makeRecord(id, x);
    return {record.id, type, record.transform, glm::vec3(1.0f)};
}

} // namespace

TEST_CASE("projection planner emits deterministic upserts for new snapshot entities") {
    WorldSnapshot snapshot;
    snapshot.tick = {42};
    snapshot.entities = {makeRecord(9, 9.0), makeRecord(3, 3.0)};
    const std::array metadata{makeMetadata(9, 2), makeMetadata(3, 1)};
    const std::array<OverteEntityDescriptor, 0> previous{};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE(plan.valid);
    REQUIRE(plan.sourceTick.index == 42);
    REQUIRE(plan.upserts.size() == 2);
    REQUIRE(plan.upserts[0].id.low == 3);
    REQUIRE(plan.upserts[1].id.low == 9);
    REQUIRE(plan.removals.empty());
    REQUIRE(plan.upserts[0].entityType == 1);
    REQUIRE(plan.upserts[0].transform.position.offset.x == 3.0);
}

TEST_CASE("projection planner omits unchanged descriptors from incremental upserts") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(2, 5.0)};
    const std::array metadata{makeMetadata(2)};
    const std::array previous{makeDescriptor(2, 5.0)};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.empty());
}

TEST_CASE("projection planner upserts only descriptors whose transform or metadata changed") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(2, 5.0), makeRecord(3, 3.0)};
    const std::array metadata{makeMetadata(2, 1), makeMetadata(3, 4)};
    const std::array previous{makeDescriptor(2, 1.0), makeDescriptor(3, 3.0, 4)};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE(plan.valid);
    REQUIRE(plan.upserts.size() == 1);
    REQUIRE(plan.upserts[0].id.low == 2);
    REQUIRE(plan.removals.empty());
}

TEST_CASE("projection planner removes only previously applied IDs absent from snapshot") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(2)};
    const std::array metadata{makeMetadata(2)};
    const std::array previous{
        makeDescriptor(8), makeDescriptor(2), makeDescriptor(5)};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.size() == 2);
    REQUIRE(plan.removals[0].low == 5);
    REQUIRE(plan.removals[1].low == 8);
}

TEST_CASE("projection planner rejects parented records instead of flattening hierarchy") {
    WorldSnapshot snapshot;
    auto child = makeRecord(2);
    child.parent = WorldEntityId{0, 1};
    snapshot.entities = {child};
    const std::array metadata{makeMetadata(2)};
    const std::array<OverteEntityDescriptor, 0> previous{};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE_FALSE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.empty());
    REQUIRE(plan.diagnostics.size() == 1);
    REQUIRE(plan.diagnostics[0].code ==
        OverteProjectionDiagnosticCode::ParentedEntityUnsupported);
}

TEST_CASE("projection planner fails closed for missing or invalid metadata") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(1), makeRecord(2)};
    const std::array metadata{
        makeMetadata(1),
        OverteEntityProjectionMetadata{{0, 2}, 0, glm::vec3(1.0f)}};
    const std::array<OverteEntityDescriptor, 0> previous{};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE_FALSE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.empty());
    REQUIRE(plan.diagnostics.size() == 2);
}

TEST_CASE("projection planner rejects duplicate snapshot and previous projection IDs") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(1), makeRecord(1)};
    const std::array metadata{makeMetadata(1)};
    const std::array previous{makeDescriptor(4), makeDescriptor(4)};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE_FALSE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.empty());
    REQUIRE(plan.diagnostics.size() == 2);
}

TEST_CASE("projection planner rejects invalid records and null previous IDs") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(0)};
    const std::array<OverteEntityProjectionMetadata, 0> metadata{};
    const std::array previous{makeDescriptor(0)};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE_FALSE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.empty());
    REQUIRE(plan.diagnostics.size() == 2);
}

TEST_CASE("projection planner rejects entity type changes unsupported by the adapter") {
    WorldSnapshot snapshot;
    snapshot.entities = {makeRecord(7)};
    const std::array metadata{makeMetadata(7, 3)};
    const std::array previous{makeDescriptor(7, 0.0, 1)};

    const auto plan = planOverteEntityTreeProjection(snapshot, metadata, previous);
    REQUIRE_FALSE(plan.valid);
    REQUIRE(plan.upserts.empty());
    REQUIRE(plan.removals.empty());
    REQUIRE(plan.diagnostics.size() == 1);
    REQUIRE(plan.diagnostics[0].code ==
        OverteProjectionDiagnosticCode::EntityTypeChangeUnsupported);
}
