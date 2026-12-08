#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include <uvw/overte/OverteEntityTreeAdapter.hpp>
#include <uvw/world/WorldSnapshot.hpp>

namespace uvw::overte {

// EntityTree-specific properties are deliberately supplied by the host/content
// layer; WorldEntityRecord remains independent of Overte entity classes.
struct OverteEntityProjectionMetadata {
    world::WorldEntityId id{};
    int entityType = 0;
    glm::vec3 baseDimensions{1.0f};
};

enum class OverteProjectionDiagnosticCode : std::uint8_t {
    InvalidSnapshotRecord,
    DuplicateSnapshotEntity,
    ParentedEntityUnsupported,
    MissingEntityMetadata,
    InvalidEntityMetadata,
    NullPreviouslyAppliedId,
    DuplicatePreviouslyAppliedId,
    InvalidPreviouslyAppliedDescriptor,
    EntityTypeChangeUnsupported
};

struct OverteProjectionDiagnostic {
    OverteProjectionDiagnosticCode code{};
    world::WorldEntityId entityId{};
};

// A deterministic, Qt-free incremental reconciliation plan. Upserts contain
// only new or changed descriptors; removals contain only IDs in the previous
// successfully-applied projection state that disappeared from the snapshot.
struct OverteEntityTreeProjectionPlan {
    world::WorldTick sourceTick{};
    bool valid{false};
    std::vector<OverteEntityDescriptor> upserts{};
    std::vector<world::WorldEntityId> removals{};
    std::vector<OverteProjectionDiagnostic> diagnostics{};
};

[[nodiscard]] OverteEntityTreeProjectionPlan planOverteEntityTreeProjection(
    const world::WorldSnapshot& snapshot,
    std::span<const OverteEntityProjectionMetadata> metadata,
    std::span<const OverteEntityDescriptor> previouslyAppliedDescriptors);

} // namespace uvw::overte
