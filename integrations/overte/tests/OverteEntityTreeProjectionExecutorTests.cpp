#include <uvw/overte/OverteEntityTreeProjectionExecutor.hpp>

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>

using namespace uvw::overte;
using namespace uvw::world;

namespace {

WorldEntityRecord record(std::uint64_t id, double x = 0.0) {
    WorldEntityRecord value;
    value.id = {0, id};
    value.transform.position.offset = {x, 0.0, 0.0};
    return value;
}

OverteEntityProjectionMetadata metadata(std::uint64_t id) {
    return {{0, id}, 1, glm::vec3(1.0f)};
}

OverteEntityDescriptor descriptor(std::uint64_t id, double x = 0.0) {
    WorldTransform transform;
    transform.position.offset = {x, 0.0, 0.0};
    return {{0, id}, 1, transform, glm::vec3(1.0f)};
}

class MockEntityTreeWriter final : public OverteEntityTreeWriter {
public:
    bool ownerThread{true};
    std::optional<WorldEntityId> failUpsert{};
    std::optional<WorldEntityId> failRemove{};
    std::map<WorldEntityId, OverteEntityDescriptor> entities{};

    bool isOnOwnerThread() const noexcept override {
        return ownerThread;
    }

    bool upsert(const OverteEntityDescriptor& value, std::string* errorOut) override {
        if (!ownerThread) {
            if (errorOut) *errorOut = "wrong thread";
            return false;
        }
        if (failUpsert && *failUpsert == value.id) {
            if (errorOut) *errorOut = "mock upsert failure";
            return false;
        }
        entities.insert_or_assign(value.id, value);
        return true;
    }

    bool remove(WorldEntityId id, std::string* errorOut) override {
        if (!ownerThread) {
            if (errorOut) *errorOut = "wrong thread";
            return false;
        }
        if (failRemove && *failRemove == id) {
            if (errorOut) *errorOut = "mock remove failure";
            return false;
        }
        entities.erase(id);
        return true;
    }
};

} // namespace

TEST_CASE("projection executor applies operations and advances the applied tick") {
    MockEntityTreeWriter writer;
    OverteEntityTreeProjectionPlan plan;
    plan.valid = true;
    plan.sourceTick = {12};
    plan.upserts = {descriptor(2, 2.0), descriptor(1, 1.0)};

    OverteEntityTreeProjectionState state;
    const auto result = applyOverteEntityTreeProjection(writer, plan, state);

    REQUIRE(result.status == OverteProjectionApplyStatus::Applied);
    REQUIRE(result.upsertsApplied == 2);
    REQUIRE(result.removalsApplied == 0);
    REQUIRE(state.hasAppliedTick);
    REQUIRE(state.lastAppliedTick.index == 12);
    REQUIRE(state.appliedDescriptors.size() == 2);
    REQUIRE(state.appliedDescriptors[0].id.low == 1);
    REQUIRE(writer.entities.size() == 2);
}

TEST_CASE("projection executor retains successful operations after a partial failure") {
    MockEntityTreeWriter writer;
    writer.failUpsert = WorldEntityId{0, 2};

    OverteEntityTreeProjectionPlan plan;
    plan.valid = true;
    plan.sourceTick = {20};
    plan.upserts = {descriptor(1, 1.0), descriptor(2, 2.0)};

    OverteEntityTreeProjectionState state;
    const auto failed = applyOverteEntityTreeProjection(writer, plan, state);

    REQUIRE(failed.status == OverteProjectionApplyStatus::AdapterFailure);
    REQUIRE(failed.failedEntityId.low == 2);
    REQUIRE(failed.upsertsApplied == 1);
    REQUIRE_FALSE(state.hasAppliedTick);
    REQUIRE(state.appliedDescriptors.size() == 1);
    REQUIRE(state.appliedDescriptors[0].id.low == 1);

    writer.failUpsert.reset();
    WorldSnapshot retrySnapshot;
    retrySnapshot.tick = {20};
    retrySnapshot.entities = {record(1, 1.0), record(2, 2.0)};
    const std::array retryMetadata{metadata(1), metadata(2)};
    const auto retryPlan = planOverteEntityTreeProjection(
        retrySnapshot, retryMetadata, state.appliedDescriptors);
    REQUIRE(retryPlan.valid);
    REQUIRE(retryPlan.upserts.size() == 1);
    REQUIRE(retryPlan.upserts[0].id.low == 2);
    const auto retried = applyOverteEntityTreeProjection(writer, retryPlan, state);
    REQUIRE(retried.status == OverteProjectionApplyStatus::Applied);
    REQUIRE(retried.upsertsApplied == 1);
    REQUIRE(state.hasAppliedTick);
    REQUIRE(state.lastAppliedTick.index == 20);
    REQUIRE(state.appliedDescriptors.size() == 2);
}

TEST_CASE("projection executor removes only IDs in its applied projection state") {
    MockEntityTreeWriter writer;
    writer.entities.emplace(WorldEntityId{0, 1}, descriptor(1));
    writer.entities.emplace(WorldEntityId{0, 2}, descriptor(2));
    writer.entities.emplace(WorldEntityId{0, 99}, descriptor(99));

    OverteEntityTreeProjectionState state;
    state.hasAppliedTick = true;
    state.lastAppliedTick = {5};
    state.appliedDescriptors = {descriptor(1), descriptor(2)};

    OverteEntityTreeProjectionPlan plan;
    plan.valid = true;
    plan.sourceTick = {6};
    plan.removals = {{0, 2}};

    const auto result = applyOverteEntityTreeProjection(writer, plan, state);
    REQUIRE(result.status == OverteProjectionApplyStatus::Applied);
    REQUIRE(result.removalsApplied == 1);
    REQUIRE_FALSE(writer.entities.contains(WorldEntityId{0, 2}));
    REQUIRE(writer.entities.contains(WorldEntityId{0, 1}));
    REQUIRE(writer.entities.contains(WorldEntityId{0, 99}));
    REQUIRE(state.appliedDescriptors.size() == 1);
}

TEST_CASE("projection executor rejects wrong-thread and stale-tick plans before writes") {
    MockEntityTreeWriter writer;
    OverteEntityTreeProjectionState state;
    state.hasAppliedTick = true;
    state.lastAppliedTick = {10};

    OverteEntityTreeProjectionPlan plan;
    plan.valid = true;
    plan.sourceTick = {9};
    plan.upserts = {descriptor(1)};

    writer.ownerThread = false;
    const auto wrongThread = applyOverteEntityTreeProjection(writer, plan, state);
    REQUIRE(wrongThread.status == OverteProjectionApplyStatus::WrongThread);
    REQUIRE(writer.entities.empty());

    writer.ownerThread = true;
    const auto stale = applyOverteEntityTreeProjection(writer, plan, state);
    REQUIRE(stale.status == OverteProjectionApplyStatus::StaleTick);
    REQUIRE(writer.entities.empty());
}

TEST_CASE("projection executor rejects invalid operation lists before mutation") {
    MockEntityTreeWriter writer;
    OverteEntityTreeProjectionState state;

    OverteEntityTreeProjectionPlan plan;
    plan.valid = true;
    plan.sourceTick = {1};
    plan.upserts = {descriptor(1)};
    plan.removals = {{0, 1}};

    const auto result = applyOverteEntityTreeProjection(writer, plan, state);
    REQUIRE(result.status == OverteProjectionApplyStatus::InvalidPlan);
    REQUIRE(writer.entities.empty());
    REQUIRE(state.appliedDescriptors.empty());
}

TEST_CASE("projection executor rejects duplicate prior state and invalid plan flags") {
    MockEntityTreeWriter writer;
    OverteEntityTreeProjectionState state;
    state.appliedDescriptors = {descriptor(1), descriptor(1)};

    OverteEntityTreeProjectionPlan plan;
    plan.valid = true;
    plan.sourceTick = {1};
    const auto invalidState = applyOverteEntityTreeProjection(writer, plan, state);
    REQUIRE(invalidState.status == OverteProjectionApplyStatus::InvalidState);

    state.appliedDescriptors.clear();
    plan.valid = false;
    const auto invalidPlan = applyOverteEntityTreeProjection(writer, plan, state);
    REQUIRE(invalidPlan.status == OverteProjectionApplyStatus::InvalidPlan);
}
