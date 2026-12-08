#include <uvw/overte/OverteEntityTreeProjectionPlanner.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace uvw::overte {
namespace {

bool validDimensions(const glm::vec3& dimensions) noexcept {
    return std::isfinite(dimensions.x) && std::isfinite(dimensions.y) &&
        std::isfinite(dimensions.z) && dimensions.x > 0.0f &&
        dimensions.y > 0.0f && dimensions.z > 0.0f;
}

} // namespace

OverteEntityTreeProjectionPlan planOverteEntityTreeProjection(
    const world::WorldSnapshot& snapshot,
    std::span<const OverteEntityProjectionMetadata> metadata,
    std::span<const world::WorldEntityId> currentlyManagedIds) {
    OverteEntityTreeProjectionPlan plan;
    plan.sourceTick = snapshot.tick;

    std::map<world::WorldEntityId, const world::WorldEntityRecord*> desired;
    for (const auto& record : snapshot.entities) {
        if (!record.isValid()) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::InvalidSnapshotRecord, record.id});
            continue;
        }
        if (!desired.emplace(record.id, &record).second) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::DuplicateSnapshotEntity, record.id});
            continue;
        }
        if (record.parent.has_value()) {
            // The current EntityTree descriptor has no explicit parent/socket
            // mapping. Reject rather than silently flattening hierarchy.
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::ParentedEntityUnsupported, record.id});
        }
    }

    std::map<world::WorldEntityId, const OverteEntityProjectionMetadata*> metadataById;
    for (const auto& item : metadata) {
        if (item.id.isNull() || item.entityType <= 0 || !validDimensions(item.baseDimensions)) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::InvalidEntityMetadata, item.id});
            continue;
        }
        if (!metadataById.emplace(item.id, &item).second) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::InvalidEntityMetadata, item.id});
        }
    }

    std::set<world::WorldEntityId> managed;
    for (const auto id : currentlyManagedIds) {
        if (id.isNull()) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::NullManagedEntityId, id});
            continue;
        }
        if (!managed.insert(id).second) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::DuplicateManagedEntityId, id});
        }
    }

    for (const auto& [id, record] : desired) {
        const auto found = metadataById.find(id);
        if (found == metadataById.end()) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::MissingEntityMetadata, id});
            continue;
        }
        if (record->parent.has_value()) {
            continue;
        }
        const auto& item = *found->second;
        plan.upserts.push_back(OverteEntityDescriptor{
            id, item.entityType, record->transform, item.baseDimensions});
    }

    // Do not emit a partially applicable plan. The caller must resolve every
    // diagnostic before touching EntityTree.
    if (!plan.diagnostics.empty()) {
        plan.upserts.clear();
        plan.removals.clear();
        return plan;
    }

    for (const auto id : managed) {
        if (!desired.contains(id)) {
            plan.removals.push_back(id);
        }
    }

    // std::map/set traversal gives stable ID ordering on every platform.
    plan.valid = true;
    return plan;
}

} // namespace uvw::overte
