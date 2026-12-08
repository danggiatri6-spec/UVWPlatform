#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_set>

#include <uvw/overte/OverteRegionCoordinates.hpp>
#include <uvw/world/WorldEntityId.hpp>
#include <uvw/world/WorldTransform.hpp>

class EntityTree;

namespace uvw::overte {

struct OverteEntityDescriptor {
    world::WorldEntityId id{};
    int entityType = 0; // EntityTypes::EntityType value; kept out of Qt headers here.
    world::WorldTransform transform{};
    glm::vec3 baseDimensions{1.0f};
};

// Thin server-side lifecycle adapter over the pinned Overte EntityTree API.
// One adapter instance belongs to one Region/EntityTree and its owning thread.
// Invoke it from the authoritative Region context; EntityTree still enforces
// Overte NodeList edit/rez permissions and does not become UVW's game authority.
class OverteEntityTreeAdapter final {
public:
    OverteEntityTreeAdapter(
        std::shared_ptr<EntityTree> tree,
        world::WorldPosition regionOrigin,
        double maxRegionDistance);

    [[nodiscard]] bool isValid() const noexcept;

    // Creates a new EntityTree item or updates an item created by this adapter.
    // Existing entities not owned by this adapter are never overwritten.
    [[nodiscard]] bool upsert(
        const OverteEntityDescriptor& descriptor,
        std::string* errorOut = nullptr);

    // Deletes only entities created/tracked by this adapter. Missing managed
    // entities are treated as already deleted; foreign entities are untouched.
    [[nodiscard]] bool remove(
        world::WorldEntityId id,
        std::string* errorOut = nullptr);

    [[nodiscard]] std::size_t managedEntityCount() const noexcept {
        return _managedIds.size();
    }

private:
    [[nodiscard]] bool validateDescriptor(
        const OverteEntityDescriptor& descriptor,
        glm::vec3& localPosition,
        glm::quat& rotation,
        glm::vec3& dimensions,
        std::string* errorOut) const;

    std::shared_ptr<EntityTree> _tree;
    world::WorldPosition _regionOrigin;
    double _maxRegionDistance{0.0};
    std::unordered_set<world::WorldEntityId, world::WorldEntityIdHash> _managedIds;
};

} // namespace uvw::overte
