#include <uvw/world/WorldEntityStore.hpp>

#include <limits>
#include <mutex>
#include <set>
#include <utility>

namespace uvw::world {

WorldEntityStoreStatus WorldEntityStore::create(WorldEntityRecord record) {
    if (!record.isValid() || record.revision != 1) {
        return WorldEntityStoreStatus::InvalidRecord;
    }

    std::unique_lock lock(mutex_);
    if (records_.contains(record.id)) {
        return WorldEntityStoreStatus::AlreadyExists;
    }

    const auto parentStatus = validateParentLocked(record.id, record.parent);
    if (parentStatus != WorldEntityStoreStatus::Success) {
        return parentStatus;
    }

    records_.emplace(record.id, std::move(record));
    return WorldEntityStoreStatus::Success;
}

WorldEntityStoreStatus WorldEntityStore::update(
    WorldEntityRecord record, std::uint64_t expectedRevision) {
    if (!record.isValid() || expectedRevision == 0 ||
        record.revision != expectedRevision) {
        return WorldEntityStoreStatus::InvalidRecord;
    }

    std::unique_lock lock(mutex_);
    const auto current = records_.find(record.id);
    if (current == records_.end()) {
        return WorldEntityStoreStatus::NotFound;
    }
    if (current->second.revision != expectedRevision) {
        return WorldEntityStoreStatus::RevisionConflict;
    }
    if (current->second.revision == std::numeric_limits<std::uint64_t>::max()) {
        return WorldEntityStoreStatus::RevisionExhausted;
    }

    const auto parentStatus = validateParentLocked(record.id, record.parent);
    if (parentStatus != WorldEntityStoreStatus::Success) {
        return parentStatus;
    }

    record.revision = current->second.revision + 1;
    current->second = std::move(record);
    return WorldEntityStoreStatus::Success;
}

WorldEntityStoreStatus WorldEntityStore::erase(
    WorldEntityId id, std::uint64_t expectedRevision) {
    if (id.isNull() || expectedRevision == 0) {
        return WorldEntityStoreStatus::InvalidRecord;
    }

    std::unique_lock lock(mutex_);
    const auto current = records_.find(id);
    if (current == records_.end()) {
        return WorldEntityStoreStatus::NotFound;
    }
    if (current->second.revision != expectedRevision) {
        return WorldEntityStoreStatus::RevisionConflict;
    }

    for (const auto& [childId, child] : records_) {
        if (childId != id && child.parent.has_value() && *child.parent == id) {
            return WorldEntityStoreStatus::HasChildren;
        }
    }

    records_.erase(current);
    return WorldEntityStoreStatus::Success;
}

std::optional<WorldEntityRecord> WorldEntityStore::find(WorldEntityId id) const {
    if (id.isNull()) {
        return std::nullopt;
    }

    std::shared_lock lock(mutex_);
    const auto it = records_.find(id);
    if (it == records_.end()) {
        return std::nullopt;
    }
    return it->second;
}

std::vector<WorldEntityRecord> WorldEntityStore::snapshot() const {
    std::shared_lock lock(mutex_);
    std::vector<WorldEntityRecord> result;
    result.reserve(records_.size());
    for (const auto& [id, record] : records_) {
        (void)id;
        result.push_back(record);
    }
    return result;
}

std::size_t WorldEntityStore::size() const {
    std::shared_lock lock(mutex_);
    return records_.size();
}

bool WorldEntityStore::parentExistsLocked(WorldEntityId parent) const {
    return records_.contains(parent);
}

WorldEntityStoreStatus WorldEntityStore::validateParentLocked(
    WorldEntityId entity, std::optional<WorldEntityId> parent) const {
    if (!parent.has_value()) {
        return WorldEntityStoreStatus::Success;
    }
    if (parent->isNull() || *parent == entity) {
        return WorldEntityStoreStatus::InvalidRecord;
    }
    if (!parentExistsLocked(*parent)) {
        return WorldEntityStoreStatus::ParentNotFound;
    }

    // Walk the proposed parent's ancestry. This prevents introducing a cycle
    // even when reparenting an existing entity.
    std::set<WorldEntityId> visited;
    auto cursor = parent;
    while (cursor.has_value()) {
        if (*cursor == entity || !visited.insert(*cursor).second) {
            return WorldEntityStoreStatus::ParentCycle;
        }
        const auto it = records_.find(*cursor);
        if (it == records_.end()) {
            return WorldEntityStoreStatus::ParentNotFound;
        }
        cursor = it->second.parent;
    }
    return WorldEntityStoreStatus::Success;
}

} // namespace uvw::world
