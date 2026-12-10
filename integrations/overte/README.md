# UVW / Overte host integration

This directory contains the versioned Overte host-side integration overlay and the UVW-to-HFM adapter source. The Overte source tree itself is not copied into this repository.

## Pinned host revision

- Repository: `overte-org/overte`
- Required commit: `3b8f0feff1ef95a14d8d18030dee7601826138ba`
- Host patches, applied in order:
  1. `patches/0001-inmemory-geometry-entrypoint.patch`
  2. `patches/0002-static-avatar-hfm-adapter-target.patch` (also adds the EntityTree target under `libraries/entities` and the Player/Avatar resolver source to Interface)

The patches are deliberately pinned to one exact upstream commit. Do not apply them to a moving branch or another commit.

## Automated patch applicability check

The GitHub Actions workflow `.github/workflows/overte-host-patch-validation.yml` checks out the exact pinned Overte commit (`3b8f0feff1ef95a14d8d18030dee7601826138ba`), preflights both patches with `git apply --check`, applies them, runs `git diff --check`, and verifies the complete expected changed-file set. This proves patch applicability only; it does not compile the Qt-backed host targets or execute a live EntityTree/Scene test.

## Apply on Windows

From PowerShell, run the script with the actual local Overte source path:

```powershell
powershell -ExecutionPolicy Bypass -File "K:\UVW\integrations\overte\scripts\apply-inmemory-geometry-patch.ps1" -OverteRoot "K:\UVW\reference\overte"
```

The script:
- checks the exact Overte HEAD commit;
- recognizes either patch as already applied;
- preflights all missing patches before applying any of them;
- refuses unrelated dirty paths;
- runs `git diff --check` after applying;
- does not commit, reset, clean, delete, or move files.

If the local Overte path differs, pass its real path. The script never assumes that `K:\UVW\reference\overte` exists.

## Enable the adapter in the Overte build

The second patch adds an optional `uvw::overte_avatar_adapter` CMake target. Configure the existing Overte build with the UVW repository path:

```powershell
cmake -S "K:\UVW\reference\overte" -B "<existing-overte-build-dir>" -DUVW_SOURCE_ROOT="K:\UVW"
```

Then build the integration targets together with the host libraries:

```powershell
cmake --build "<existing-overte-build-dir>" --config Release --target uvw_overte_avatar_adapter uvw_overte_entity_tree_adapter interface model-networking render-utils
```

The adapter target adds UVW `avatar_core` and `avatar_asset` as subdirectories with their standalone test targets disabled for this host build. It publicly links to Overte's existing `model-baker`, `model-networking` and `render-utils` targets so consumers of the adapter also receive the HFM, ModelCache, Model and Scene interfaces. If the configured Overte build does not expose these targets at the point where `model-networking` is configured, resolve that target-order issue in the host overlay rather than copying Overte headers or libraries into UVW.

## UVW world entity lifecycle adapter

The pinned host overlay also adds `uvw::overte_entity_tree_adapter` after Overte's `entities` target is defined. This target includes `OvertePlayerSessionRegistry.cpp` so the same identity bridge tested by standalone CI is present in the host integration. Its source is:

- `include/uvw/overte/OverteEntityTreeAdapter.hpp`
- `src/OverteEntityTreeAdapter.cpp`

The adapter accepts a UVW `WorldEntityId`, `WorldTransform`, Overte entity type, and base dimensions. It rejects any entity bounds that would be clamped beyond Overte's finite `HALF_TREE_SCALE` extent. It converts the large-world position relative to the adapter's immutable Region Origin, applies transform scale to dimensions, converts the identity through RFC 4122 UUID bytes, and uses Overte's native `EntityTree::addEntity`, `updateEntity`, `findEntityByEntityItemID`, and `deleteEntity` lifecycle.

Ownership is deliberately conservative: an adapter instance tracks weak references to the exact EntityItem objects it successfully created, not only their UUIDs. It refuses to overwrite or delete an existing EntityTree item that it did not create, including a foreign item that later reuses a formerly managed UUID. Because Overte's delete path can recursively collect descendants, removal is refused while any child is attached beneath a managed item. An entity type cannot be changed by an upsert. The adapter captures its owner thread at construction and rejects upsert, remove, and managed-count reads from any other thread. It is intended to be constructed and used on the authoritative Region/EntityTree thread. Overte still enforces its NodeList edit/rez permissions; this adapter does not bypass them and does not itself implement UVW game authority. The first implementation does not add cross-thread dispatch or durable ownership recovery.

Host build target (after applying the pinned patches and configuring with `UVW_SOURCE_ROOT`):

```powershell
cmake --build "<existing-overte-build-dir>" --config Release --target uvw_overte_entity_tree_adapter
```

This target is compiled against the real Qt-backed Overte `entities` library, not the standalone UVW CI. The standalone Ubuntu/Windows workspace tests cover the Qt-free coordinate and UUID primitives; a successful host build and a live EntityTree create/update/delete test are still required before calling this end-to-end integration verified.

### Snapshot-to-EntityTree projection planning

The Qt-free planner is implemented in:

- `include/uvw/overte/OverteEntityTreeProjectionPlanner.hpp`
- `src/OverteEntityTreeProjectionPlanner.cpp`
- `tests/OverteEntityTreeProjectionPlannerTests.cpp`

It accepts one immutable `WorldSnapshot`, host-supplied per-entity metadata (Overte entity type and base dimensions), and the last successfully applied descriptors. It produces a deterministic incremental plan tagged with the source tick:

- upsert operations are generated only for new or changed descriptors, in stable `WorldEntityId` order;
- removals are generated only for previously applied descriptors whose IDs are absent from the desired snapshot;
- duplicate IDs, invalid records/metadata, missing metadata, and null/duplicate ownership IDs produce diagnostics;
- any diagnostic invalidates the entire plan and clears all operations, so callers cannot accidentally apply a partial projection;
- entity-type changes are rejected during planning because the current adapter deliberately does not mutate an existing EntityTree item's type;
- parented records are rejected for now because the current descriptor does not carry an EntityTree parent relationship. The planner will not silently flatten a hierarchy.

The planner compares the desired descriptor (identity, type, world transform, and base dimensions) against the last successfully applied descriptor. Exact value equality is used because both values are derived from the same authoritative snapshot stream; a changed descriptor emits an upsert. The host must apply the plan on the EntityTree owning thread, call the existing adapter only for emitted upserts/removals, and update its applied-descriptor state only after successful operations. Per-operation host failures and partial application therefore remain observable and require a subsequent planning pass. The planner is not a network protocol or EntityTree transaction executor. Foreign EntityTree items remain protected by the adapter's existing ownership checks.

The Qt-free `OverteEntityTreeWriter` interface separates execution from the Qt-backed adapter. `OverteEntityTreeProjectionExecutor` applies a valid plan serially, rejects wrong-thread and stale-tick plans, preflights duplicate/overlapping/unmanaged operations, and updates its applied-descriptor state after each successful host operation. If an operation fails midway, the state records the successful prefix while leaving the last fully applied tick unchanged; the caller can take a fresh snapshot, re-plan against that partial state, and retry. The real adapter implements the same interface.

The planner and executor are compiled into the Qt-free `uvw::overte_world_adapter` library and covered by standalone Catch2 tests on Ubuntu/Windows CI. The pinned Overte host patch also compiles the planner/executor alongside `OverteEntityTreeAdapter.cpp`. This still does not compile the Qt-backed adapter on standalone CI or prove a live EntityTree projection.

## Player ↔ AvatarManager session resolver

The Interface overlay compiles `src/OverteAvatarSessionResolver.cpp` into the existing `interface` executable. Its public header is `include/uvw/overte/OverteAvatarSessionResolver.hpp`.

- `resolvePlayer()` looks up the current session in `OvertePlayerSessionRegistry`, then calls the existing `AvatarManager::getAvatarBySessionID()`.
- `resolveSession()` converts the 16 RFC 4122 bytes to `QUuid` and performs the same native lookup.
- `localAvatar()` returns `AvatarManager::getMyAvatar()` directly.
- All calls reject access from outside `AvatarManager::thread()`.
- The resolver is read-only: AvatarManager/AvatarHashMap/AvatarMixer continue to own avatar creation, replication, updates, and removal.

A null session UUID is rejected for remote lookups because the registry reserves it as the local/self sentinel. The resolver returns an empty pointer when the PlayerId is unbound, the remote Avatar is not currently present, or the call is made from the wrong thread. This is a presentation lookup only; UVW Region Authority remains authoritative for gameplay state.

## Region-local coordinate boundary

Overte's current EntityTree/Octree and Bullet path use finite, single-precision region-local coordinates. UVW's platform `WorldPosition` remains a 64-bit cell + double-offset value and must not be narrowed from its global origin directly to `glm::vec3`.

The checked conversion adapter is:

- `include/uvw/overte/OverteRegionCoordinates.hpp`
- `src/OverteRegionCoordinates.cpp`
- `tests/OverteRegionCoordinatesTests.cpp`
- CMake target: `uvw::overte_world_adapter`

Usage:

```cpp
auto local = uvw::overte::toOverteLocalPosition(
    playerWorldPosition, regionOrigin, /*maxDistance=*/512.0,
    /*maxFloatError=*/0.001);
if (!local) {
    // Position is outside this region, non-canonical, or loses too much
    // precision when represented by Overte's float coordinate.
    return;
}
```

The inverse conversion adds an Overte local `glm::vec3` back to the authoritative region origin and enforces the same explicit maximum region radius. The region distance and float precision budget are caller policy; the adapter does not silently clamp or rebase. The initial 512m example corresponds to Overte PhysicsEngine's `HALF_SIMULATION_EXTENT`, not a declaration that every UVW region must have that size.

Standalone tests cover very large absolute cell coordinates, local conversion, round-trip behavior, out-of-region rejection in both directions, float precision budget, invalid inputs, and RFC 4122 UUID byte-order/identity round trips. These tests validate the coordinate boundary only; they do not prove a live Overte host or Region Authority integration.

### Entity identity mapping

Overte's `EntityItemID` derives from `QUuid`; its entity packet reader uses RFC 4122 UUID bytes. UVW now has an explicit, Qt-independent byte mapping:

- `include/uvw/overte/OverteEntityId.hpp`
- `src/OverteEntityId.cpp`
- `tests/OverteEntityIdTests.cpp`

`WorldEntityId.high` and `.low` are encoded as two consecutive unsigned 64-bit big-endian words. This is the exact 16-byte sequence passed to/from Overte `QUuid::fromRfc4122()` / `QUuid::toRfc4122()`. The mapping preserves the all-zero null sentinel. Host code must use RFC 4122 byte conversion; do not construct a QUuid by reinterpreting the in-memory layout of the two uint64 values.

The adapter tests cover a known byte vector, null identity, and arbitrary 128-bit round trips. The mapping does not yet provide a persistent ID registry or prove that UVW entities are inserted into a live EntityTree.

## Current Avatar-to-HFM path

The new adapter is in:

- `include/uvw/overte/AvatarAssetToHFM.hpp`
- `src/AvatarAssetToHFM.cpp`
- `include/uvw/overte/OvertePoseBridge.hpp`
- `src/OvertePoseBridge.cpp`
- `include/uvw/overte/AvatarModelInstance.hpp`
- `src/AvatarModelInstance.cpp`
- `CMakeLists.txt` (`uvw::overte_pose_bridge` and `uvw_overte_adapter_tests` standalone C++20 verification)
- `tests/OvertePoseBridgeTests.cpp`

Its entry point is:

```cpp
uvw::overte::ProcessedAvatarHfm result =
    uvw::overte::buildProcessedAvatarHfm(avatarAsset);
```

On success, the result contains a Baker-processed `HFMModel` and its `MaterialMapping`. The intended host sequence is:

```text
UVW AvatarAsset
  -> static bind-pose HFM conversion
  -> Overte baker::Baker
  -> ModelCache::createGeometryFromProcessedHFMModel
  -> Model::setGeometryFromMemory
  -> Model::addToScene
  -> Scene::enqueueTransaction
```

### Deliberate first-milestone limits

This first adapter is a **static/bind-pose display path**, not the complete native Avatar backend:

- When the asset has no deform skeleton, it creates a synthetic `UVW_StaticRoot` joint and one identity cluster per mesh, following the static OBJ serializer pattern. When a deform skeleton exists, it maps the real joint hierarchy and bind matrices.
- It expands indexed triangles into per-part vertex streams so each HFM part owns the vertex indices it references.
- It maps linear base-color/emissive values through the same linear-to-sRGB conversion used by Overte's glTF serializer, plus metallic, roughness, opacity, alpha mode/cutoff and double-sided culling into Overte material data.
- The synthetic root is marked as a non-skinned static model (`hasSkeletonJoints = false`), matching the intent of Overte's OBJ static-mesh path.
- It uses Overte's Baker to generate the actual `graphics::Mesh` objects before Geometry creation.
- UVW variable-influence LBS data is mapped to Overte's four-influence vertex format using a per-mesh joint-to-cluster remap; the four strongest influences are retained and renormalized when a vertex has more than four. Runtime pose driving, MorphTargets, texture resource uploads and clothing/appearance overlays are not connected yet. The function reports deferred data as warnings; the original AvatarAsset remains unchanged.
- Texture references are not silently treated as loaded textures. The current adapter maps scalar material factors only.

The Model/Scene lifecycle wrapper is now included:

```cpp
auto built = uvw::overte::createAvatarModelInstance(modelCache, avatarAsset);
if (built.succeeded()) {
    built.instance->addToScene(scene, &error);
}
// Later, on the Model owning thread:
built.instance->removeFromScene(&error);
```

`AvatarModelInstance` checks Model thread affinity, rejects null/different Scenes, adds/removes render items through Overte `Model::addToScene` / `removeFromScene`, and submits the resulting transactions through `Scene::enqueueTransaction`. Call `removeFromScene()` before releasing the instance; it deliberately does not hide Scene mutation inside its destructor.

The next implementation step is to add host-side automated tests around the full create/install/add/remove path and validate LBS bind-pose rendering. After that, add runtime pose updates, Morph GPU buffers and texture uploads.

## Verification boundary

- The host patches (`0001`, `0002` including `OvertePoseBridge.cpp`) and adapter source are versioned in UVW.
- **Standalone C++20 pose bridge (`uvw::overte_pose_bridge` + `uvw_overte_adapter_tests`)**: Compiled and passed in both Debug and Release (`6/6` CTest suites passed) using `MockOverteJointSink` (validating reordered/missing skeletons, BoneID identity checks, BindPose restoration, invalid rotation/scale diagnostics, pause/resume/stop/loop, destruction lifecycle, model switching, and thread-affinity rejection).
- **Overte host build (`uvw::overte_avatar_adapter` linked against `model-baker` / `model-networking` / `render-utils`) and live Overte Scene**: **Not executed** on this machine because local Overte dependencies (Qt5/Qt6, Conan/vcpkg Overte packages) are not installed and `K:\vr-audit-repos\overte` is a shallow clone at `306d7a9f1aeb2877fec531227adaaa9d0f828dd2` rather than the pinned `3b8f0feff1ef95a14d8d18030dee7601826138ba` commit.
- A successful standalone C++ compile or mock-sink test is not proof of a visible animated Avatar in a live Overte Scene.
- Do not report the live Avatar as rendered until a real Overte host build, Scene screenshot, and runtime log exist.

The patch files in this directory are the version-controlled source of truth for the host overlay until a dedicated UVW Overte fork is established. Never edit ignored files under `reference/overte` without also updating the corresponding tracked patch here.
