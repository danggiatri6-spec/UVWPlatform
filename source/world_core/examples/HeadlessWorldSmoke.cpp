#include <uvw/world/WorldCommand.hpp>
#include <uvw/world/WorldRuntime.hpp>

#include <cstdlib>
#include <iostream>

using namespace uvw::world;

int main() {
    WorldRuntime runtime;

    WorldEntityRecord entity;
    entity.id = WorldEntityId{0x55565757ULL, 0x0000000000000001ULL};

    const auto created = runtime.apply(CreateEntityCommand{entity});
    if (created.status != WorldEntityStoreStatus::Success ||
        created.observedTick != WorldTick{0}) {
        std::cerr << "headless smoke: entity creation failed\n";
        return EXIT_FAILURE;
    }

    entity.transform.position.offset = {12.5, 0.0, -3.0};
    const auto updated = runtime.apply(UpdateEntityCommand{entity, 1});
    if (updated.status != WorldEntityStoreStatus::Success ||
        updated.observedTick != WorldTick{0}) {
        std::cerr << "headless smoke: entity update failed\n";
        return EXIT_FAILURE;
    }

    const auto advanced = runtime.advanceTick();
    if (!advanced || *advanced != WorldTick{1}) {
        std::cerr << "headless smoke: tick advancement failed\n";
        return EXIT_FAILURE;
    }

    const WorldSnapshot snapshot = runtime.snapshot();
    if (snapshot.tick != WorldTick{1} || snapshot.entities.size() != 1) {
        std::cerr << "headless smoke: snapshot identity/count mismatch\n";
        return EXIT_FAILURE;
    }

    const auto& captured = snapshot.entities.front();
    if (captured.id != entity.id || captured.revision != 2 ||
        captured.transform.position.offset.x != 12.5 ||
        captured.transform.position.offset.z != -3.0) {
        std::cerr << "headless smoke: snapshot state mismatch\n";
        return EXIT_FAILURE;
    }

    std::cout << "Headless World Runtime OK: tick=" << snapshot.tick.index
              << ", entities=" << snapshot.entities.size()
              << ", entity_revision=" << captured.revision << '\n';
    return EXIT_SUCCESS;
}
