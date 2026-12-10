#pragma once

#include <optional>
#include <mutex>

#include <uvw/world/WorldCommand.hpp>

#include <uvw/world/WorldEntityStore.hpp>
#include <uvw/world/WorldSnapshot.hpp>
#include <uvw/world/WorldTick.hpp>

namespace uvw::world {

// A small synchronized owner for the first headless world-runtime slice.
// Scheduling, persistence, authority, and system ordering remain host concerns.
class WorldRuntime {
public:
    explicit WorldRuntime(WorldTick initialTick = {}) noexcept;

    [[nodiscard]] WorldCommandResult apply(const WorldCommand& command);

    [[nodiscard]] WorldEntityStoreStatus createEntity(WorldEntityRecord record);
    [[nodiscard]] WorldEntityStoreStatus updateEntity(
        WorldEntityRecord record, std::uint64_t expectedRevision);
    [[nodiscard]] WorldEntityStoreStatus eraseEntity(
        WorldEntityId id, std::uint64_t expectedRevision);
    [[nodiscard]] std::optional<WorldEntityRecord> findEntity(WorldEntityId id) const;

    // Advances exactly one logical step. Returns nullopt instead of wrapping
    // when the uint64 tick space is exhausted.
    [[nodiscard]] std::optional<WorldTick> advanceTick();

    // Captures tick and entities under one runtime lock, yielding a coherent
    // process-local snapshot ordered by stable entity ID.
    [[nodiscard]] WorldSnapshot snapshot() const;

private:
    mutable std::mutex mutex_;
    WorldTick tick_{};
    WorldEntityStore entities_{};
};

} // namespace uvw::world
