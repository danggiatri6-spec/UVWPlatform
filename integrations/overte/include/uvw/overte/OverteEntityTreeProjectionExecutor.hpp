#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <uvw/overte/OverteEntityTreeAdapter.hpp>
#include <uvw/overte/OverteEntityTreeProjectionPlanner.hpp>

namespace uvw::overte {

struct OverteEntityTreeProjectionState {
    bool hasAppliedTick{false};
    world::WorldTick lastAppliedTick{};
    // Sorted by WorldEntityId; updated after each successful host operation.
    std::vector<OverteEntityDescriptor> appliedDescriptors{};
};

enum class OverteProjectionApplyStatus : std::uint8_t {
    Applied,
    InvalidPlan,
    WrongThread,
    StaleTick,
    InvalidState,
    AdapterFailure
};

struct OverteProjectionApplyResult {
    OverteProjectionApplyStatus status{OverteProjectionApplyStatus::InvalidPlan};
    world::WorldTick sourceTick{};
    std::size_t upsertsApplied{0};
    std::size_t removalsApplied{0};
    world::WorldEntityId failedEntityId{};
    std::string error{};
};

// Applies a valid plan serially on the EntityTree owner thread. State is
// advanced per successful operation, so a partial failure can be retried
// without pretending that the entire snapshot was applied.
[[nodiscard]] OverteProjectionApplyResult applyOverteEntityTreeProjection(
    OverteEntityTreeWriter& adapter,
    const OverteEntityTreeProjectionPlan& plan,
    OverteEntityTreeProjectionState& state);

} // namespace uvw::overte
