# UVW / Overte host integration

This directory contains the versioned Overte host-side integration overlay. The Overte source tree itself is not copied into this repository.

## Pinned host revision

- Repository: `overte-org/overte`
- Required commit: `3b8f0feff1ef95a14d8d18030dee7601826138ba`
- Patch: `patches/0001-inmemory-geometry-entrypoint.patch`

The patch is deliberately pinned to one exact upstream commit. Do not apply it to a moving branch or another commit.

## Apply on Windows

From PowerShell, run the script with the actual local Overte source path:

```powershell
pwsh -ExecutionPolicy Bypass -File "K:\UVW\integrations\overte\scripts\apply-inmemory-geometry-patch.ps1" -OverteRoot "K:\UVW\reference\overte"
```

The script:
- checks the exact Overte HEAD commit;
- refuses to modify a dirty Overte working tree;
- performs `git apply --check` before applying;
- recognizes the exact patch as already applied;
- runs `git diff --check` after applying;
- does not commit, reset, clean, delete, or move files.

If the local Overte path differs, pass its real path. The script never assumes that `K:\UVW\reference\overte` exists.

## First in-memory geometry path

The host patch adds two deliberately narrow APIs:

1. `ModelCache::createGeometryFromProcessedHFMModel(...)`
   - accepts an already-baked `HFMModel` plus its `MaterialMapping`;
   - reuses Overte's existing `GeometryResource::setGeometryDefinition` path to create mesh parts and NetworkMaterials;
   - returns an independently owned `Geometry` copy, so the temporary resource can be destroyed safely.
2. `Model::setGeometryFromMemory(...)`
   - installs the prepared geometry without starting a URL request;
   - is one-shot for a fresh Model instance, requires the Model's owning thread, and must be called before Scene insertion;
   - copies the Geometry/material state into the Model;
   - disconnects any pending URL-backed watcher before replacing geometry.

The intended caller sequence is:

```text
UVW AvatarAsset
  -> UVW-to-HFM conversion
  -> Overte baker::Baker
  -> ModelCache::createGeometryFromProcessedHFMModel
  -> Model::setGeometryFromMemory
  -> Model::addToScene
  -> Scene::enqueueTransaction
```

The UVW-to-HFM converter is not included in this first patch. The HFM input must already be processed by Overte's Baker and must contain at least one mesh and one joint. A static mesh therefore needs a valid synthetic root joint so Overte Model can initialize one MeshState per mesh. `setGeometryFromMemory` intentionally rejects a Model that already owns geometry, has initialized rig state, or has Scene render items; create a fresh Model for each initial installation.

## Current implementation boundary

- The patch is a host integration change, not a completed UVW renderer backend.
- The affected upstream CMake targets are named `model-networking` and `render-utils` in their respective `CMakeLists.txt` files. Build those targets first; a full `interface` build is only needed if the configured build tree cannot resolve the library targets independently.
- It does not yet convert UVW vertex, material, skeleton, skinning, or morph data into HFM.
- It does not yet create or display an Avatar by itself.
- It has not been compiled against the local Overte checkout. Antigravity must apply it and perform the first host build because the actual Overte build tree is local.
- Do not report the first Avatar as rendered until a real Overte Scene screenshot and corresponding runtime log exist.

The patch files in this directory are the version-controlled source of truth for the host overlay until a dedicated UVW Overte fork is established. Never edit ignored files under `reference/overte` without also updating the corresponding tracked patch here.
