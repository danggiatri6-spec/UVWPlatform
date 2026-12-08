#pragma once

#include <vector>

#include <uvw/world/WorldCommand.hpp>
#include <uvw/world/WorldSnapshot.hpp>

namespace uvw::world {

// A system reads one immutable world snapshot and emits commands for the host
// to apply later. It does not receive mutable runtime access, and this
// interface intentionally defines no scheduler, ordering, phases, or threading
// policy.
class WorldSystem {
public:
    virtual ~WorldSystem() = default;

    [[nodiscard]] virtual std::vector<WorldCommand> run(
        const WorldSnapshot& input) const = 0;
};

} // namespace uvw::world
