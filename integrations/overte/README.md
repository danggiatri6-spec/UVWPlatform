# UVW / Overte host integration

This directory contains the versioned Overte host-side integration overlay and the UVW-to-HFM adapter source. The Overte source tree itself is not copied into this repository.

## Pinned host revision

- Repository: `overte-org/overte`
- Required commit: `3b8f0feff1ef95a14d8d18030dee7601826138ba`
- Host patches, applied in order:
  1. `patches/0001-inmemory-geometry-entrypoint.patch`
  2. `patches/0002-static-avatar-hfm-adapter-target.patch`

The patches are deliberately pinned to one exact upstream commit. Do not apply them to a moving branch or another commit.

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

Then build the integration target together with the host libraries:

```powershell
cmake --build "<existing-overte-build-dir>" --config Release --target uvw_overte_avatar_adapter model-networking render-utils
```

The adapter target adds UVW `avatar_core` and `avatar_asset` as subdirectories with their standalone test targets disabled for this host build. It publicly links to Overte's existing `model-baker`, `model-networking` and `render-utils` targets so consumers of the adapter also receive the HFM, ModelCache, Model and Scene interfaces. If the configured Overte build does not expose these targets at the point where `model-networking` is configured, resolve that target-order issue in the host overlay rather than copying Overte headers or libraries into UVW.

## Current Avatar-to-HFM path

The new adapter is in:

- `include/uvw/overte/AvatarAssetToHFM.hpp`
- `src/AvatarAssetToHFM.cpp`
- `include/uvw/overte/AvatarModelInstance.hpp`
- `src/AvatarModelInstance.cpp`

Its entry point is:

```cpp
uvw::overte::ProcessedAvatarHfm result =
    uvw::overte::buildProcessedAvatarHfm(avatarAsset);
```

On success, the result contains a Baker-processed `HFMModel` and its `MaterialMapping`. The intended host sequence is:

```text
UVW AvatarAsset
  -> HFM skeleton / per-mesh LBS cluster conversion
  -> Overte baker::Baker
  -> ModelCache::createGeometryFromProcessedHFMModel
  -> Model::setGeometryFromMemory (initial bind pose)
  -> Model::addToScene
  -> Scene::enqueueTransaction
  -> RuntimePoseState local TRS
  -> Model::setJointState (Model owning thread)
```

### Deliberate first-milestone limits

This adapter now supports **bind-pose installation plus CPU-side runtime skeleton pose updates**, but is not yet the complete native Avatar backend:

- When the asset has no deform skeleton, it creates a synthetic `UVW_StaticRoot` joint and one identity cluster per mesh, following the static OBJ serializer pattern. When a deform skeleton exists, it maps the real joint hierarchy and bind matrices.
- It expands indexed triangles into per-part vertex streams so each HFM part owns the vertex indices it references.
- It maps linear base-color/emissive values through the same linear-to-sRGB conversion used by Overte's glTF serializer, plus metallic, roughness, opacity, alpha mode/cutoff and double-sided culling into Overte material data.
- The synthetic root is marked as a non-skinned static model (`hasSkeletonJoints = false`), matching the intent of Overte's OBJ static-mesh path.
- It uses Overte's Baker to generate the actual `graphics::Mesh` objects before Geometry creation.
- UVW variable-influence LBS data is mapped to Overte's four-influence vertex format using a per-mesh joint-to-cluster remap; the four strongest influences are retained and renormalized when a vertex has more than four. The initial Model is installed in bind pose. `AvatarModelInstance::applyPose` transfers each UVW `RuntimePoseState` local rotation/translation to Overte `Model::setJointState` on the Model owning thread, after checking exact joint names/order/parents and unchanged bind scales. Overte's public joint-state setter does not expose runtime scale updates, so changed joint scales are rejected.
- UVW `MorphTargetData` is expanded through HFM `originalIndices` into sparse per-mesh `HFMBlendshape` channels. `AvatarModelInstance::applyMorphs` maps per-instance `RuntimeMorphState` weights and logical-expression bindings to the global HFM channel order, then calls Overte `Model::setBlendshapeCoefficients` / `updateBlendshapes`. Overte's existing `ModelBlender` performs packed blendshape-offset generation and the GPU buffer path; UVW does not duplicate that renderer implementation.
- Texture references are not silently treated as loaded textures. The current adapter maps scalar material factors only.

The Model/Scene lifecycle and animation wrapper is now included:

```cpp
auto built = uvw::overte::createAvatarModelInstance(modelCache, *avatarAsset);
if (built.succeeded()) {
    built.instance->addToScene(scene, &error);
}

// Each frame, on the Model owning thread:
built.instance->updateAnimation(animationPlayer, deltaSeconds, avatarInstance, &error);

// Morph-only updates (e.g. facial expression / body slider changes):
built.instance->applyMorphs(avatarInstance, &error);

// Before releasing the instance, on the Model owning thread:
built.instance->removeFromScene(&error);
```

`updateAnimation` advances the existing UVW `AnimationPlayer`, evaluates the target `AvatarInstance` pose, forwards local joint rotation/translation to Overte `Model::setJointState`, then applies current Morph weights. It is an explicit per-frame call; unchanged joint transforms are filtered against the last applied pose to avoid redundant Rig writes. `applyMorphs` can also be called independently for slider/expression changes. No scheduler or automatic cross-thread dispatch is added yet.

`AvatarModelInstance` checks Model thread affinity, rejects null/different Scenes, adds/removes render items through Overte `Model::addToScene` / `removeFromScene`, and submits the resulting transactions through `Scene::enqueueTransaction`. Call `removeFromScene()` before releasing the instance; it deliberately does not hide Scene mutation inside its destructor.

The RuntimePoseState-to-Rig, AnimationPlayer and Morph-to-Overte ModelBlender bridges are now present in source, but they have not been compiled or exercised in an Overte Scene. Next add host-side automated tests for create/install/add/remove, bind-pose LBS, single-joint rotation, repeated pose updates, Morph channel expansion and skeleton mismatch rejection. Texture resource uploads and appearance overlays follow after that.

## Verification boundary

- The host patches and adapter source are versioned in UVW.
- No local Overte build or scene test has been run for this adapter yet.
- A successful C++ compile is not proof of a visible Avatar.
- Do not report the first Avatar as rendered until a real Overte Scene screenshot and corresponding runtime log exist.

The patch files in this directory are the version-controlled source of truth for the host overlay until a dedicated UVW Overte fork is established. Never edit ignored files under `reference/overte` without also updating the corresponding tracked patch here.
