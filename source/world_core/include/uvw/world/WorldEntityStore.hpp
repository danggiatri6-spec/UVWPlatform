#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <shared_mutex>
#include <vector>

#include <uvw/world/WorldEntityRecord.hpp>

namespace uvw::world {

enum class WorldEntityStoreStatus {
    Success,
    InvalidRecord,
    AlreadyExists,
    NotFound,
    ParentNotFound,
    ParentCycle,
    RevisionConflict,
    RevisionExhausted,
    HasChildren
};

// Thread-safe in-memory entity store for the first headless world-runtime
// slice. It owns record revisions and enforces parent-reference integrity.
// Persistence, replication, component storage, and authority are separate
// systems and are intentionally not implemented here.
class WorldEntityStore {
public:
    [[nodiscard]] WorldEntityStoreStatus create(WorldEntityRecord record);
    [[nodiscard]] WorldEntityStoreStatus update(
        WorldEntityRecord record, std::uint64_t expectedRevision);
    [[nodiscard]] WorldEntityStoreStatus erase(
        WorldEntityId id, std::uint64_t expectedRevision);

    [[nodiscard]] std::optional<WorldEntityRecord> find(WorldEntityId id) const;
    [[nodiscard]] std::vector<WorldEntityRecord> snapshot() const;
    [[nodiscard]] std::size_t size() const noexcept;

private:
    [[nodiscard]] bool parentExistsLocked(WorldEntityId parent) const;
    [[nodiscard]] WorldEntityStoreStatus validateParentLocked(
        WorldEntityId entity, std::optional<WorldEntityId> parent) const;

    mutable std::shared_mutex mutex_;
    std::map<WorldEntityId, WorldEntityRecord> records_;
};

} // namespace uvw::world
