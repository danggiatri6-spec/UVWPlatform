#pragma once

#include <compare>
#include <cstdint>

namespace uvw::world {

// A deterministic simulation-step identifier. Wall-clock scheduling and
// catch-up policy belong to the runtime/host, not this value type.
struct WorldTick {
    std::uint64_t index{0};

    auto operator<=>(const WorldTick&) const = default;
};

} // namespace uvw::world
