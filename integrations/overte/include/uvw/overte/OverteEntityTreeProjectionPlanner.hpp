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
    NullManagedEntityId,
    DuplicateManagedEntityId
};

struct OverteProjectionDiagnostic {
    OverteProjectionDiagnosticCode code{};
    world::WorldEntityId entityId{};
};

// A deterministic, Qt-free reconciliation plan. It upserts every desired
// snapshot entity and removes only IDs reported as currently adapter-owned.
// Applying the plan is a separate owner-thread operation.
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
    std::span<const world::WorldEntityId> currentlyManagedIds);

} // namespace uvw::overte
