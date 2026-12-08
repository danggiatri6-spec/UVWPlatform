#include <uvw/overte/OverteEntityTreeProjectionPlanner.hpp>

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

bool sameVec3(const glm::vec3& lhs, const glm::vec3& rhs) noexcept {
    return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
}

bool samePosition(const world::WorldPosition& lhs, const world::WorldPosition& rhs) noexcept {
    return lhs.cell == rhs.cell &&
        lhs.offset.x == rhs.offset.x &&
        lhs.offset.y == rhs.offset.y &&
        lhs.offset.z == rhs.offset.z;
}

bool sameTransform(const world::WorldTransform& lhs, const world::WorldTransform& rhs) noexcept {
    return samePosition(lhs.position, rhs.position) &&
        lhs.rotation.w == rhs.rotation.w &&
        lhs.rotation.x == rhs.rotation.x &&
        lhs.rotation.y == rhs.rotation.y &&
        lhs.rotation.z == rhs.rotation.z &&
        lhs.scale.x == rhs.scale.x &&
        lhs.scale.y == rhs.scale.y &&
        lhs.scale.z == rhs.scale.z;
}

bool sameDescriptor(
    const OverteEntityDescriptor& lhs,
    const OverteEntityDescriptor& rhs) noexcept {
    return lhs.id == rhs.id &&
        lhs.entityType == rhs.entityType &&
        sameTransform(lhs.transform, rhs.transform) &&
        sameVec3(lhs.baseDimensions, rhs.baseDimensions);
}

bool validDescriptor(const OverteEntityDescriptor& descriptor) noexcept {
    return !descriptor.id.isNull() && descriptor.entityType > 0 &&
        descriptor.transform.isValid() && validDimensions(descriptor.baseDimensions);
}

} // namespace

OverteEntityTreeProjectionPlan planOverteEntityTreeProjection(
    const world::WorldSnapshot& snapshot,
    std::span<const OverteEntityProjectionMetadata> metadata,
    std::span<const OverteEntityDescriptor> previouslyAppliedDescriptors) {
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
            // mapping. Reject rather than silently flattening the hierarchy.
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

    std::map<world::WorldEntityId, const OverteEntityDescriptor*> previousById;
    for (const auto& descriptor : previouslyAppliedDescriptors) {
        if (!validDescriptor(descriptor)) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::InvalidPreviouslyAppliedDescriptor,
                descriptor.id});
            continue;
        }
        if (!previousById.emplace(descriptor.id, &descriptor).second) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::DuplicatePreviouslyAppliedId,
                descriptor.id});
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
        OverteEntityDescriptor desiredDescriptor{
            id, item.entityType, record->transform, item.baseDimensions};
        const auto previous = previousById.find(id);
        if (previous != previousById.end() &&
            previous->second->entityType != desiredDescriptor.entityType) {
            plan.diagnostics.push_back({
                OverteProjectionDiagnosticCode::EntityTypeChangeUnsupported, id});
            continue;
        }
        if (previous == previousById.end() ||
            !sameDescriptor(desiredDescriptor, *previous->second)) {
            plan.upserts.push_back(std::move(desiredDescriptor));
        }
    }

    // Do not emit a partially applicable plan. The caller must resolve every
    // diagnostic before touching EntityTree.
    if (!plan.diagnostics.empty()) {
        plan.upserts.clear();
        plan.removals.clear();
        return plan;
    }

    for (const auto& [id, descriptor] : previousById) {
        (void)descriptor;
        if (!desired.contains(id)) {
            plan.removals.push_back(id);
        }
    }

    // std::map traversal gives stable ID ordering on every platform.
    plan.valid = true;
    return plan;
}

} // namespace uvw::overte
