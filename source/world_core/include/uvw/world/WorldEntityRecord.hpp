#pragma once

#include <cstdint>
#include <optional>

#include <uvw/world/WorldEntityId.hpp>
#include <uvw/world/WorldTransform.hpp>

namespace uvw::world {

// Minimal world-owned entity state shared by headless and rendered hosts.
// Component storage, replication, persistence I/O, and lifecycle policy are
// intentionally owned by higher-level runtime systems.
struct WorldEntityRecord {
    WorldEntityId id{};
    std::optional<WorldEntityId> parent{};
    WorldTransform transform{};
    std::uint64_t revision{1};

    [[nodiscard]] bool isValid() const noexcept {
        if (id.isNull() || revision == 0 || !transform.isValid()) {
            return false;
        }
        return !parent.has_value() || (!parent->isNull() && *parent != id);
    }
};

} // namespace uvw::world
