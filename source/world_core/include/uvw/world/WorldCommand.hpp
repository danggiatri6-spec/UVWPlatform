#pragma once

#include <cstdint>
#include <variant>

#include <uvw/world/WorldEntityRecord.hpp>
#include <uvw/world/WorldEntityId.hpp>
#include <uvw/world/WorldEntityStore.hpp>
#include <uvw/world/WorldTick.hpp>

namespace uvw::world {

struct CreateEntityCommand {
    WorldEntityRecord record{};
};

struct UpdateEntityCommand {
    WorldEntityRecord record{};
    std::uint64_t expectedRevision{0};
};

struct DeleteEntityCommand {
    WorldEntityId id{};
    std::uint64_t expectedRevision{0};
};

using WorldCommand = std::variant<
    CreateEntityCommand,
    UpdateEntityCommand,
    DeleteEntityCommand>;

struct WorldCommandResult {
    WorldEntityStoreStatus status{WorldEntityStoreStatus::InvalidRecord};
    WorldTick observedTick{};
};

} // namespace uvw::world
