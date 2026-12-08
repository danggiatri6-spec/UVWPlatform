#include <uvw/world/WorldRuntime.hpp>

#include <limits>
#include <utility>
#include <type_traits>
#include <variant>

namespace uvw::world {

WorldRuntime::WorldRuntime(WorldTick initialTick) noexcept
    : tick_(initialTick) {
}

WorldCommandResult WorldRuntime::apply(const WorldCommand& command) {
    std::lock_guard lock(mutex_);
    const auto status = std::visit([this](const auto& value) -> WorldEntityStoreStatus {
        using Command = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<Command, CreateEntityCommand>) {
            return entities_.create(value.record);
        } else if constexpr (std::is_same_v<Command, UpdateEntityCommand>) {
            return entities_.update(value.record, value.expectedRevision);
        } else {
            return entities_.erase(value.id, value.expectedRevision);
        }
    }, command);
    return WorldCommandResult{status, tick_};
}

WorldEntityStoreStatus WorldRuntime::createEntity(WorldEntityRecord record) {
    std::lock_guard lock(mutex_);
    return entities_.create(std::move(record));
}

WorldEntityStoreStatus WorldRuntime::updateEntity(
    WorldEntityRecord record, std::uint64_t expectedRevision) {
    std::lock_guard lock(mutex_);
    return entities_.update(std::move(record), expectedRevision);
}

WorldEntityStoreStatus WorldRuntime::eraseEntity(
    WorldEntityId id, std::uint64_t expectedRevision) {
    std::lock_guard lock(mutex_);
    return entities_.erase(id, expectedRevision);
}

std::optional<WorldEntityRecord> WorldRuntime::findEntity(WorldEntityId id) const {
    std::lock_guard lock(mutex_);
    return entities_.find(id);
}

std::optional<WorldTick> WorldRuntime::advanceTick() {
    std::lock_guard lock(mutex_);
    if (tick_.index == std::numeric_limits<std::uint64_t>::max()) {
        return std::nullopt;
    }
    ++tick_.index;
    return tick_;
}

WorldSnapshot WorldRuntime::snapshot() const {
    std::lock_guard lock(mutex_);
    return WorldSnapshot{tick_, entities_.snapshot()};
}

} // namespace uvw::world
