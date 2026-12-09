#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>

#include <uvw/overte/OverteRegionCoordinates.hpp>
#include <uvw/world/WorldEntityId.hpp>
#include <uvw/world/WorldTransform.hpp>

class EntityTree;
class EntityItem;

namespace uvw::overte {

struct OverteEntityDescriptor {
    world::WorldEntityId id{};
    int entityType = 0; // EntityTypes::EntityType value; kept out of Qt headers here.
    world::WorldTransform transform{};
    glm::vec3 baseDimensions{1.0f};
};

// Minimal host operation interface so projection execution can be tested without
// linking Qt or constructing an Overte EntityTree.
class OverteEntityTreeWriter {
public:
    virtual ~OverteEntityTreeWriter() = default;
    [[nodiscard]] virtual bool isOnOwnerThread() const noexcept = 0;
    [[nodiscard]] virtual bool upsert(
        const OverteEntityDescriptor& descriptor,
        std::string* errorOut = nullptr) = 0;
    [[nodiscard]] virtual bool remove(
        world::WorldEntityId id,
        std::string* errorOut = nullptr) = 0;
};

// Thin server-side lifecycle adapter over the pinned Overte EntityTree API.
// One adapter instance belongs to one Region/EntityTree and is thread-affine to
// the thread on which it is constructed. Invoke it from the authoritative
// Region context; EntityTree still enforces its own edit/rez permissions.
class OverteEntityTreeAdapter final : public OverteEntityTreeWriter {
public:
    OverteEntityTreeAdapter(
        std::shared_ptr<EntityTree> tree,
        world::WorldPosition regionOrigin,
        double maxRegionDistance);

    [[nodiscard]] bool isValid() const noexcept;
    [[nodiscard]] bool isOnOwnerThread() const noexcept override;

    // Creates a new EntityTree item or updates an item created by this adapter.
    // Existing entities not owned by this adapter are never overwritten.
    [[nodiscard]] bool upsert(
        const OverteEntityDescriptor& descriptor,
        std::string* errorOut = nullptr) override;

    // Deletes only entities created/tracked by this adapter. Missing managed
    // entities are treated as already deleted; foreign entities are untouched.
    [[nodiscard]] bool remove(
        world::WorldEntityId id,
        std::string* errorOut = nullptr) override;

    // The managed-object ownership map is thread-affine too. Returns false
    // without reading it when called from a non-owner thread.
    [[nodiscard]] bool tryGetManagedEntityCount(std::size_t& countOut) const noexcept;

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
    std::thread::id _ownerThread;
    std::unordered_map<world::WorldEntityId, std::weak_ptr<EntityItem>, world::WorldEntityIdHash> _managedEntities;
};

} // namespace uvw::overte
