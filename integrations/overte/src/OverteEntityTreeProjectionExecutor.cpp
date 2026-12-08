#include <uvw/overte/OverteEntityTreeProjectionExecutor.hpp>

#include <cmath>
#include <map>
#include <set>
#include <utility>

namespace uvw::overte {
namespace {

void writeState(
    OverteEntityTreeProjectionState& state,
    const std::map<world::WorldEntityId, OverteEntityDescriptor>& descriptors) {
    state.appliedDescriptors.clear();
    state.appliedDescriptors.reserve(descriptors.size());
    for (const auto& [id, descriptor] : descriptors) {
        (void)id;
        state.appliedDescriptors.push_back(descriptor);
    }
}

bool validDescriptor(const OverteEntityDescriptor& descriptor) noexcept {
    return !descriptor.id.isNull() && descriptor.entityType > 0 &&
        descriptor.transform.isValid() &&
        std::isfinite(descriptor.baseDimensions.x) &&
        std::isfinite(descriptor.baseDimensions.y) &&
        std::isfinite(descriptor.baseDimensions.z) &&
        descriptor.baseDimensions.x > 0.0f &&
        descriptor.baseDimensions.y > 0.0f &&
        descriptor.baseDimensions.z > 0.0f;
}

} // namespace

OverteProjectionApplyResult applyOverteEntityTreeProjection(
    OverteEntityTreeAdapter& adapter,
    const OverteEntityTreeProjectionPlan& plan,
    OverteEntityTreeProjectionState& state) {
    OverteProjectionApplyResult result;
    result.sourceTick = plan.sourceTick;

    if (!plan.valid) {
        result.status = OverteProjectionApplyStatus::InvalidPlan;
        result.error = "Projection plan is invalid and cannot be applied.";
        return result;
    }
    if (!adapter.isOnOwnerThread()) {
        result.status = OverteProjectionApplyStatus::WrongThread;
        result.error = "Projection executor must run on the EntityTree adapter owner thread.";
        return result;
    }
    if (state.hasAppliedTick && plan.sourceTick < state.lastAppliedTick) {
        result.status = OverteProjectionApplyStatus::StaleTick;
        result.error = "Projection plan tick is older than the last fully applied tick.";
        return result;
    }

    std::map<world::WorldEntityId, OverteEntityDescriptor> applied;
    for (const auto& descriptor : state.appliedDescriptors) {
        if (!validDescriptor(descriptor) ||
            !applied.emplace(descriptor.id, descriptor).second) {
            result.status = OverteProjectionApplyStatus::InvalidState;
            result.error = "Previously applied projection state contains an invalid or duplicate descriptor.";
            return result;
        }
    }

    std::set<world::WorldEntityId> operationIds;
    for (const auto& descriptor : plan.upserts) {
        if (!validDescriptor(descriptor) || !operationIds.insert(descriptor.id).second) {
            result.status = OverteProjectionApplyStatus::InvalidPlan;
            result.error = "Projection plan contains an invalid or duplicate upsert descriptor.";
            return result;
        }
    }
    for (const auto id : plan.removals) {
        if (id.isNull() || !operationIds.insert(id).second || !applied.contains(id)) {
            result.status = OverteProjectionApplyStatus::InvalidPlan;
            result.error = "Projection plan contains a null, duplicate, overlapping, or unmanaged removal ID.";
            result.failedEntityId = id;
            return result;
        }
    }

    for (const auto& descriptor : plan.upserts) {
        std::string error;
        if (!adapter.upsert(descriptor, &error)) {
            writeState(state, applied);
            result.status = OverteProjectionApplyStatus::AdapterFailure;
            result.failedEntityId = descriptor.id;
            result.error = error.empty() ? "EntityTree rejected an upsert operation." : std::move(error);
            return result;
        }
        applied.insert_or_assign(descriptor.id, descriptor);
        ++result.upsertsApplied;
    }

    for (const auto id : plan.removals) {
        std::string error;
        if (!adapter.remove(id, &error)) {
            writeState(state, applied);
            result.status = OverteProjectionApplyStatus::AdapterFailure;
            result.failedEntityId = id;
            result.error = error.empty() ? "EntityTree rejected a removal operation." : std::move(error);
            return result;
        }
        applied.erase(id);
        ++result.removalsApplied;
    }

    writeState(state, applied);
    state.lastAppliedTick = plan.sourceTick;
    state.hasAppliedTick = true;
    result.status = OverteProjectionApplyStatus::Applied;
    return result;
}

} // namespace uvw::overte
