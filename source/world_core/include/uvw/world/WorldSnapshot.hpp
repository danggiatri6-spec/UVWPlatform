#pragma once

#include <vector>

#include <uvw/world/WorldEntityRecord.hpp>
#include <uvw/world/WorldTick.hpp>

namespace uvw::world {

// Value snapshot of the in-memory runtime at one logical tick.
// It is immutable by convention after publication; it is not a wire format.
struct WorldSnapshot {
    WorldTick tick{};
    std::vector<WorldEntityRecord> entities{};
};

} // namespace uvw::world
