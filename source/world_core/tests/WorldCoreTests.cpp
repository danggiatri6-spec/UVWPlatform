#include <uvw/world/WorldEntityId.hpp>
#include <uvw/world/WorldEntityRecord.hpp>
#include <uvw/world/WorldEntityStore.hpp>
#include <uvw/world/WorldPosition.hpp>
#include <uvw/world/WorldRuntime.hpp>
#include <uvw/world/WorldSystem.hpp>
#include <uvw/world/WorldTransform.hpp>
#include <uvw/world/WorldTick.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <unordered_set>

using namespace uvw::world;

TEST_CASE("WorldEntityId is stable, comparable, and hashable") {
    const WorldEntityId a{0x1234, 0x5678};
    const WorldEntityId b{0x1234, 0x5678};
    const WorldEntityId c{0x1234, 0x5679};

    REQUIRE(a);
    REQUIRE(a == b);
    REQUIRE(a != c);
    REQUIRE(WorldEntityId{}.isNull());

    std::unordered_set<WorldEntityId, WorldEntityIdHash> ids;
    ids.insert(a);
    ids.insert(b);
    ids.insert(c);
    REQUIRE(ids.size() == 2);
}

TEST_CASE("WorldPosition normalizes positive and negative cell crossings") {
    WorldPosition p{{0, 0, 0}, {128.0, -128.0, 384.25}};
    REQUIRE(p.normalize());
    REQUIRE((p.cell == WorldCell{1, 0, 2}));
    REQUIRE(p.offset.x == -128.0);
    REQUIRE(p.offset.y == -128.0);
    REQUIRE(p.offset.z == -127.75);
    REQUIRE(p.isCanonical());

    REQUIRE(p.addDelta({-256.0, 300.0, -0.25}));
    REQUIRE((p.cell == WorldCell{0, 1, 2}));
    REQUIRE(p.offset.x == -128.0);
    REQUIRE(p.offset.y == -84.0);
    REQUIRE(p.offset.z == -128.0);
    REQUIRE(p.isCanonical());
}

TEST_CASE("WorldPosition relative conversion is origin-relative and bounded") {
    WorldPosition origin{{1000000, -1000000, 2}, {12.0, 4.0, -8.0}};
    WorldPosition p = origin;
    REQUIRE(p.addDelta({12.5, -5.0, 20.0}));

    const auto relative = p.relativeTo(origin, 100.0);
    REQUIRE(relative.has_value());
    REQUIRE(relative->x == 12.5);
    REQUIRE(relative->y == -5.0);
    REQUIRE(relative->z == 20.0);
    REQUIRE_FALSE(p.relativeTo(origin, 10.0).has_value());
}

TEST_CASE("WorldPosition preserves local precision at very large cell coordinates") {
    constexpr std::int64_t baseCell = 9007199254740993LL; // Beyond exact integer range of double.
    WorldPosition origin{{baseCell, 0, 0}, {0.0, 0.0, 0.0}};
    WorldPosition nearby{{baseCell + 1, 0, 0}, {0.0, 0.0, 0.0}};

    const auto relative = nearby.relativeTo(origin, 300.0);
    REQUIRE(relative.has_value());
    REQUIRE(relative->x == WorldPosition::CellSize);
    REQUIRE(relative->y == 0.0);
    REQUIRE(relative->z == 0.0);

    WorldPosition negativeOrigin{{-baseCell, 0, 0}, {0.0, 0.0, 0.0}};
    WorldPosition negativeNearby{{-baseCell + 1, 0, 0}, {0.0, 0.0, 0.0}};
    const auto negativeRelative = negativeNearby.relativeTo(negativeOrigin, 300.0);
    REQUIRE(negativeRelative.has_value());
    REQUIRE(negativeRelative->x == WorldPosition::CellSize);

    WorldPosition minimumCell{{std::numeric_limits<std::int64_t>::min(), 0, 0}, {0.0, 0.0, 0.0}};
    WorldPosition maximumCell{{std::numeric_limits<std::int64_t>::max(), 0, 0}, {0.0, 0.0, 0.0}};
    REQUIRE_FALSE(maximumCell.relativeTo(minimumCell, 1.0e9).has_value());
}

TEST_CASE("WorldPosition rejects non-finite input and integer overflow transactionally") {
    WorldPosition invalid{{0, 0, 0}, {std::numeric_limits<double>::infinity(), 0.0, 0.0}};
    const auto before = invalid;
    REQUIRE_FALSE(invalid.normalize());
    REQUIRE(invalid.cell == before.cell);
    REQUIRE(std::isinf(invalid.offset.x));

    WorldPosition overflow{{std::numeric_limits<std::int64_t>::max(), 0, 0},
                           {WorldPosition::HalfCellSize, 0.0, 0.0}};
    const auto overflowBefore = overflow;
    REQUIRE_FALSE(overflow.normalize());
    REQUIRE(overflow.cell == overflowBefore.cell);
    REQUIRE(overflow.offset == overflowBefore.offset);

    WorldPosition valid{};
    REQUIRE_FALSE(valid.addDelta({std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0}));
    REQUIRE((valid.cell == WorldCell{0, 0, 0}));
    REQUIRE(glm::all(glm::equal(valid.offset, glm::dvec3(0.0))));
}

TEST_CASE("WorldTransform validates normalized rotation and non-zero finite scale") {
    WorldTransform t;
    REQUIRE(t.isValid());

    t.rotation = glm::dquat(2.0, 0.0, 0.0, 0.0);
    REQUIRE_FALSE(t.isValid());
    REQUIRE(t.normalizeRotation());
    REQUIRE(t.isValid());

    t.scale.x = 0.0;
    REQUIRE_FALSE(t.isValid());
    t.scale.x = std::numeric_limits<double>::quiet_NaN();
    REQUIRE_FALSE(t.isValid());

    t.scale = {-1.0, 1.0, 1.0};
    REQUIRE(t.isValid());
}

TEST_CASE("WorldTick is a monotonic comparable value identifier") {
    const WorldTick first{41};
    const WorldTick next{42};
    REQUIRE(first < next);
    REQUIRE(first != next);
    REQUIRE(WorldTick{41} == first);
}

TEST_CASE("WorldEntityRecord validates identity, parent, revision, and transform") {
    WorldEntityRecord record;
    record.id = WorldEntityId{0x1, 0x2};
    REQUIRE(record.isValid());

    record.parent = WorldEntityId{0x3, 0x4};
    REQUIRE(record.isValid());

    record.parent = record.id;
    REQUIRE_FALSE(record.isValid());

    record.parent = WorldEntityId{};
    REQUIRE_FALSE(record.isValid());

    record.parent.reset();
    record.revision = 0;
    REQUIRE_FALSE(record.isValid());

    record.revision = 1;
    record.transform.position.offset.x = std::numeric_limits<double>::infinity();
    REQUIRE_FALSE(record.isValid());
}

TEST_CASE("WorldEntityStore creates, finds, updates, and erases entities") {
    WorldEntityStore store;
    WorldEntityRecord record;
    record.id = WorldEntityId{0x10, 0x01};

    REQUIRE(store.create(record) == WorldEntityStoreStatus::Success);
    REQUIRE(store.create(record) == WorldEntityStoreStatus::AlreadyExists);
    REQUIRE(store.size() == 1);

    auto found = store.find(record.id);
    REQUIRE(found.has_value());
    REQUIRE(found->revision == 1);

    found->transform.position.offset.x = 12.0;
    REQUIRE(store.update(*found, 1) == WorldEntityStoreStatus::Success);

    const auto updated = store.find(record.id);
    REQUIRE(updated.has_value());
    REQUIRE(updated->revision == 2);
    REQUIRE(updated->transform.position.offset.x == 12.0);

    REQUIRE(store.update(*found, 1) == WorldEntityStoreStatus::RevisionConflict);
    REQUIRE(store.erase(record.id, 1) == WorldEntityStoreStatus::RevisionConflict);
    REQUIRE(store.erase(record.id, 2) == WorldEntityStoreStatus::Success);
    REQUIRE_FALSE(store.find(record.id).has_value());
    REQUIRE(store.size() == 0);
}

TEST_CASE("WorldEntityStore enforces parent existence and prevents cycles") {
    WorldEntityStore store;
    const WorldEntityId rootId{0x20, 0x01};
    const WorldEntityId childId{0x20, 0x02};

    WorldEntityRecord root;
    root.id = rootId;
    WorldEntityRecord child;
    child.id = childId;
    child.parent = rootId;

    REQUIRE(store.create(child) == WorldEntityStoreStatus::ParentNotFound);
    REQUIRE(store.create(root) == WorldEntityStoreStatus::Success);
    REQUIRE(store.create(child) == WorldEntityStoreStatus::Success);
    REQUIRE(store.erase(rootId, 1) == WorldEntityStoreStatus::HasChildren);

    auto rootRecord = store.find(rootId);
    REQUIRE(rootRecord.has_value());
    rootRecord->parent = childId;
    REQUIRE(store.update(*rootRecord, 1) == WorldEntityStoreStatus::ParentCycle);

    REQUIRE(store.erase(childId, 1) == WorldEntityStoreStatus::Success);
    REQUIRE(store.erase(rootId, 1) == WorldEntityStoreStatus::Success);
}

TEST_CASE("WorldEntityStore snapshot has deterministic entity ID order") {
    WorldEntityStore store;
    WorldEntityRecord later;
    later.id = WorldEntityId{0x30, 0x02};
    WorldEntityRecord earlier;
    earlier.id = WorldEntityId{0x30, 0x01};

    REQUIRE(store.create(later) == WorldEntityStoreStatus::Success);
    REQUIRE(store.create(earlier) == WorldEntityStoreStatus::Success);

    const auto records = store.snapshot();
    REQUIRE(records.size() == 2);
    REQUIRE(records[0].id == earlier.id);
    REQUIRE(records[1].id == later.id);
}

TEST_CASE("WorldEntityStore rejects invalid records and stale writes") {
    WorldEntityStore store;
    WorldEntityRecord invalid;
    REQUIRE(store.create(invalid) == WorldEntityStoreStatus::InvalidRecord);

    WorldEntityRecord record;
    record.id = WorldEntityId{0x40, 0x01};
    REQUIRE(store.create(record) == WorldEntityStoreStatus::Success);

    auto replacement = store.find(record.id);
    REQUIRE(replacement.has_value());
    replacement->revision = 7;
    REQUIRE(store.update(*replacement, 1) == WorldEntityStoreStatus::InvalidRecord);
    REQUIRE(store.erase(record.id, 0) == WorldEntityStoreStatus::InvalidRecord);
}


TEST_CASE("WorldRuntime advances ticks and captures coherent entity snapshots") {
    WorldRuntime runtime;
    WorldEntityRecord first;
    first.id = WorldEntityId{0x50, 0x02};
    WorldEntityRecord second;
    second.id = WorldEntityId{0x50, 0x01};

    REQUIRE(runtime.createEntity(first) == WorldEntityStoreStatus::Success);
    REQUIRE(runtime.createEntity(second) == WorldEntityStoreStatus::Success);

    const auto initial = runtime.snapshot();
    REQUIRE(initial.tick == WorldTick{0});
    REQUIRE(initial.entities.size() == 2);
    REQUIRE(initial.entities[0].id == second.id);
    REQUIRE(initial.entities[1].id == first.id);

    const auto advanced = runtime.advanceTick();
    REQUIRE(advanced.has_value());
    REQUIRE(*advanced == WorldTick{1});

    auto moving = runtime.findEntity(first.id);
    REQUIRE(moving.has_value());
    moving->transform.position.offset.x = 25.0;
    REQUIRE(runtime.updateEntity(*moving, 1) == WorldEntityStoreStatus::Success);

    const auto afterUpdate = runtime.snapshot();
    REQUIRE(afterUpdate.tick == WorldTick{1});
    REQUIRE(afterUpdate.entities[1].revision == 2);
    REQUIRE(afterUpdate.entities[1].transform.position.offset.x == 25.0);
}

TEST_CASE("WorldRuntime does not wrap an exhausted WorldTick") {
    WorldRuntime runtime{WorldTick{std::numeric_limits<std::uint64_t>::max()}};
    REQUIRE_FALSE(runtime.advanceTick().has_value());
    REQUIRE(runtime.snapshot().tick.index == std::numeric_limits<std::uint64_t>::max());
}


TEST_CASE("WorldRuntime applies typed entity commands at one observed tick") {
    WorldRuntime runtime;
    const WorldEntityId id{0x60, 0x01};

    WorldEntityRecord record;
    record.id = id;
    const auto created = runtime.apply(CreateEntityCommand{record});
    REQUIRE(created.status == WorldEntityStoreStatus::Success);
    REQUIRE(created.observedTick == WorldTick{0});

    record.transform.position.offset.z = 9.0;
    const auto updated = runtime.apply(UpdateEntityCommand{record, 1});
    REQUIRE(updated.status == WorldEntityStoreStatus::Success);
    REQUIRE(updated.observedTick == WorldTick{0});

    const auto advanced = runtime.advanceTick();
    REQUIRE(advanced.has_value());
    REQUIRE(*advanced == WorldTick{1});

    const auto erased = runtime.apply(DeleteEntityCommand{id, 2});
    REQUIRE(erased.status == WorldEntityStoreStatus::Success);
    REQUIRE(erased.observedTick == WorldTick{1});
    REQUIRE_FALSE(runtime.findEntity(id).has_value());
}

TEST_CASE("WorldSystem transforms immutable snapshots into deferred commands") {
    class MoveEntitySystem final : public WorldSystem {
    public:
        [[nodiscard]] std::vector<WorldCommand> run(
            const WorldSnapshot& input) const override {
            if (input.entities.empty()) {
                return {};
            }

            WorldEntityRecord moved = input.entities.front();
            moved.transform.position.offset.x += 4.0;
            return {UpdateEntityCommand{moved, moved.revision}};
        }
    };

    WorldRuntime runtime;
    WorldEntityRecord entity;
    entity.id = WorldEntityId{0x70, 0x01};
    REQUIRE(runtime.createEntity(entity) == WorldEntityStoreStatus::Success);

    const WorldSnapshot input = runtime.snapshot();
    const MoveEntitySystem system;
    const auto commands = system.run(input);

    REQUIRE(commands.size() == 1);
    REQUIRE(std::holds_alternative<UpdateEntityCommand>(commands.front()));

    const auto unchanged = runtime.findEntity(entity.id);
    REQUIRE(unchanged.has_value());
    REQUIRE(unchanged->revision == 1);
    REQUIRE(unchanged->transform.position.offset.x == 0.0);

    const auto applied = runtime.apply(commands.front());
    REQUIRE(applied.status == WorldEntityStoreStatus::Success);
    REQUIRE(applied.observedTick == input.tick);

    const auto moved = runtime.findEntity(entity.id);
    REQUIRE(moved.has_value());
    REQUIRE(moved->revision == 2);
    REQUIRE(moved->transform.position.offset.x == 4.0);
}

