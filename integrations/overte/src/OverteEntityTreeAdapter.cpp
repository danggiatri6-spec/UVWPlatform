#include <uvw/overte/OverteEntityTreeAdapter.hpp>

#include <cmath>
#include <utility>

#include <QByteArray>
#include <QUuid>

#include <EntityItem.h>
#include <EntityItemID.h>
#include <EntityItemProperties.h>
#include <EntityTree.h>

#include <uvw/overte/OverteEntityId.hpp>

namespace uvw::overte {
namespace {

void setError(std::string* errorOut, const std::string& message) {
    if (errorOut) {
        *errorOut = message;
    }
}

bool isFinitePositive(const glm::vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) &&
        value.x > 0.0f && value.y > 0.0f && value.z > 0.0f;
}

EntityItemID toEntityItemId(world::WorldEntityId id) {
    const auto bytes = toOverteEntityUuidBytes(id);
    const QByteArray encoded(
        reinterpret_cast<const char*>(bytes.data()),
        static_cast<int>(bytes.size()));
    return EntityItemID(QUuid::fromRfc4122(encoded));
}

} // namespace

OverteEntityTreeAdapter::OverteEntityTreeAdapter(
    std::shared_ptr<EntityTree> tree,
    world::WorldPosition regionOrigin,
    double maxRegionDistance)
    : _tree(std::move(tree)),
      _regionOrigin(std::move(regionOrigin)),
      _maxRegionDistance(maxRegionDistance),
      _ownerThread(std::this_thread::get_id()) {
}

bool OverteEntityTreeAdapter::isValid() const noexcept {
    return _tree && _regionOrigin.isCanonical() &&
        std::isfinite(_maxRegionDistance) && _maxRegionDistance >= 0.0;
}

bool OverteEntityTreeAdapter::isOnOwnerThread() const noexcept {
    return std::this_thread::get_id() == _ownerThread;
}

bool OverteEntityTreeAdapter::tryGetManagedEntityCount(
    std::size_t& countOut) const noexcept {
    if (!isOnOwnerThread()) {
        return false;
    }
    countOut = _managedEntities.size();
    return true;
}

bool OverteEntityTreeAdapter::validateDescriptor(
    const OverteEntityDescriptor& descriptor,
    glm::vec3& localPosition,
    glm::quat& rotation,
    glm::vec3& dimensions,
    std::string* errorOut) const {
    if (!isOnOwnerThread()) {
        setError(errorOut, "OverteEntityTreeAdapter called from a non-owner thread.");
        return false;
    }
    if (!isValid()) {
        setError(errorOut, "OverteEntityTreeAdapter has no valid EntityTree or region bounds.");
        return false;
    }
    if (descriptor.id.isNull()) {
        setError(errorOut, "WorldEntityId must not be null.");
        return false;
    }
    if (descriptor.entityType <= static_cast<int>(EntityTypes::Unknown) ||
        descriptor.entityType >= static_cast<int>(EntityTypes::NUM_TYPES)) {
        setError(errorOut, "Overte entity type must be a valid non-zero EntityTypes::EntityType value.");
        return false;
    }
    if (!descriptor.transform.isValid()) {
        setError(errorOut, "WorldTransform is invalid.");
        return false;
    }
    if (!isFinitePositive(descriptor.baseDimensions)) {
        setError(errorOut, "Base entity dimensions must be finite and positive.");
        return false;
    }

    const auto converted = toOverteLocalPosition(
        descriptor.transform.position, _regionOrigin, _maxRegionDistance);
    if (!converted) {
        setError(errorOut, "WorldPosition is outside this region or exceeds Overte float precision budget.");
        return false;
    }

    const auto& q = descriptor.transform.rotation;
    rotation = glm::normalize(glm::quat(
        static_cast<float>(q.w),
        static_cast<float>(q.x),
        static_cast<float>(q.y),
        static_cast<float>(q.z)));
    if (!std::isfinite(rotation.w) || !std::isfinite(rotation.x) ||
        !std::isfinite(rotation.y) || !std::isfinite(rotation.z)) {
        setError(errorOut, "WorldTransform rotation cannot be represented by Overte's float quaternion.");
        return false;
    }

    const glm::vec3 scale(
        static_cast<float>(descriptor.transform.scale.x),
        static_cast<float>(descriptor.transform.scale.y),
        static_cast<float>(descriptor.transform.scale.z));
    dimensions = descriptor.baseDimensions * scale;
    if (!isFinitePositive(dimensions)) {
        setError(errorOut, "Scaled dimensions are not finite and positive in Overte float precision.");
        return false;
    }

    // EntityItemProperties::setPosition clamps to +/- HALF_TREE_SCALE.
    // Reject out-of-tree bounds here rather than silently accepting a clamped pose.
    const float halfExtent = static_cast<float>(HALF_TREE_SCALE);
    if (std::abs(converted->x) + dimensions.x * 0.5f > halfExtent ||
        std::abs(converted->y) + dimensions.y * 0.5f > halfExtent ||
        std::abs(converted->z) + dimensions.z * 0.5f > halfExtent) {
        setError(errorOut, "Entity bounds exceed Overte's finite EntityTree coordinate extent.");
        return false;
    }

    localPosition = *converted;
    return true;
}

bool OverteEntityTreeAdapter::upsert(
    const OverteEntityDescriptor& descriptor,
    std::string* errorOut) {
    glm::vec3 localPosition;
    glm::quat rotation;
    glm::vec3 dimensions;
    if (!validateDescriptor(descriptor, localPosition, rotation, dimensions, errorOut)) {
        return false;
    }

    const EntityItemID entityId = toEntityItemId(descriptor.id);
    const auto existing = _tree->findEntityByEntityItemID(entityId);
    const auto managed = _managedEntities.find(descriptor.id);

    if (existing && managed == _managedEntities.end()) {
        setError(errorOut, "EntityTree UUID collision: refusing to overwrite an entity not created by this adapter.");
        return false;
    }
    if (existing) {
        const auto tracked = managed->second.lock();
        if (!tracked || tracked.get() != existing.get()) {
            setError(errorOut, "EntityTree UUID was reused by a different item; refusing to overwrite it.");
            return false;
        }
    }
    if (existing && existing->getType() != static_cast<EntityTypes::EntityType>(descriptor.entityType)) {
        setError(errorOut, "Managed EntityTree entity type cannot be changed by upsert.");
        return false;
    }
    if (existing && existing->getLocked()) {
        setError(errorOut, "Managed EntityTree entity is locked and cannot be updated by this adapter.");
        return false;
    }

    EntityItemProperties properties;
    properties.setPosition(localPosition);
    properties.setRotation(rotation);
    properties.setDimensions(dimensions);
    if (!existing) {
        properties.setType(static_cast<EntityTypes::EntityType>(descriptor.entityType));
        const auto created = _tree->addEntity(entityId, properties);
        if (!created) {
            setError(errorOut, "Overte EntityTree rejected entity creation.");
            return false;
        }
        _managedEntities.insert_or_assign(descriptor.id, created);
        return true;
    }

    if (!_tree->updateEntity(entityId, properties)) {
        setError(errorOut, "Overte EntityTree rejected entity update.");
        return false;
    }
    return true;
}

bool OverteEntityTreeAdapter::remove(
    world::WorldEntityId id,
    std::string* errorOut) {
    if (!isOnOwnerThread()) {
        setError(errorOut, "OverteEntityTreeAdapter called from a non-owner thread.");
        return false;
    }
    if (!isValid()) {
        setError(errorOut, "OverteEntityTreeAdapter has no valid EntityTree or region bounds.");
        return false;
    }
    if (id.isNull()) {
        setError(errorOut, "WorldEntityId must not be null.");
        return false;
    }
    const auto managed = _managedEntities.find(id);
    const EntityItemID entityId = toEntityItemId(id);
    const auto existing = _tree->findEntityByEntityItemID(entityId);

    if (managed == _managedEntities.end()) {
        if (existing) {
            setError(errorOut, "Refusing to delete an EntityTree item not owned by this adapter.");
            return false;
        }
        return true;
    }

    if (!existing) {
        _managedEntities.erase(managed);
        return true;
    }

    const auto tracked = managed->second.lock();
    if (!tracked || tracked.get() != existing.get()) {
        setError(errorOut, "EntityTree UUID was reused by a different item; refusing to delete it.");
        return false;
    }

    // EntityTree::deleteEntity recursively collects descendants. This adapter
    // does not own parent/child projections, so never delete a managed root
    // while another subsystem has attached children beneath it.
    if (!existing->getChildren().empty()) {
        setError(errorOut, "Refusing to delete a managed entity that has child entities.");
        return false;
    }

    _tree->deleteEntity(entityId, false, true);
    if (_tree->findEntityByEntityItemID(entityId)) {
        setError(errorOut, "Overte EntityTree did not remove the managed entity.");
        return false;
    }
    _managedEntities.erase(id);
    return true;
}

} // namespace uvw::overte
