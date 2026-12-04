# AvatarRenderBridge Contract — Milestone 2A-1

**Status:** Initial engine-independent contract implemented on branch `feature/avatar-render-bridge-core`.

**Scope:** Connect the existing UVW Avatar Runtime to a renderer backend without introducing an Overte, Vulkan, SDL, or other RHI dependency into Avatar code.

## Existing source contracts used

The bridge is built on the current repository types:

- `uvw::asset::AvatarAsset`: immutable asset data containing meshes, materials, skinning, morph targets, skeleton and resource references.
- `uvw::runtime::avatar::AvatarInstance`: per-instance lifecycle and mutable state.
- `RuntimePoseState::poseBuffer().skinMatrices()`: current skinning matrices in deform-skeleton joint order.
- `RuntimeMorphState::morphEntries()`: current per-instance direct morph weights and mesh indices.
- `RuntimeMorphState::expressionWeight()`: current logical expression weights, kept separate from direct morph weights.
- `AvatarInstance::avatarCapabilities()`: runtime feature gates derived from the source asset.

The bridge does not redefine these structures and does not alter the Avatar Runtime public API.

## Boundary

```text
AvatarInstance / AvatarAsset
          |
          v
    AvatarRenderBridge
          |
          v
   IAvatarRenderBackend
          |
          v
  Engine-specific renderer
```

## Backend responsibilities

An implementation of `IAvatarRenderBackend` must:

1. Create renderer resources from an `AvatarAsset` and return a non-zero handle.
2. Copy/upload the data it needs during `createAvatar`; it must not retain references into the caller's asset.
3. Use the supplied `RenderAvatarCapabilities` (computed by Avatar Runtime) as the feature gate for morph and animation support.
4. Interpret pose matrices in the exact deform-skeleton joint order used by `AvatarAsset::deformSkeleton`.
5. Apply direct morph weights against immutable morph target data in the asset.
6. Resolve logical expression weights through `AvatarAsset::expressions`, combine them with direct morph weights, and clamp each result to its `MorphTargetData` weight range. Apply the capability/category rules represented by `RenderAvatarCapabilities`.
7. Own GPU buffers, textures, material instances and other renderer-specific resources.
8. Release all resources in `destroyAvatar`.

The backend receives the whole asset at creation, so it can inspect mesh layouts, submesh material indices, PBR factors, texture ResourceIds, skinning CSR data and morph target arrays. Actual GPU conversion remains backend-specific.

## Bridge lifecycle

- `attach(instance)`: requires a Ready instance; creates one backend resource and records the handle by AvatarInstanceId.
- `synchronize(instance)`: evaluates forward kinematics and skin matrices when the instance has a pose; forwards skin matrices, direct morph weights and logical expression weights.
- `detach(instanceId)`: releases one backend resource.
- `detachAll()` / destructor: releases all remaining backend resources.

The bridge is render-thread driven. The initial implementation intentionally has no internal mutex or cross-thread queue. A future Viewer integration must marshal calls to the renderer's owning thread. The backend must outlive the bridge.

## Explicit limitations

- No Overte-specific implementation exists in this change.
- No GPU upload, shader, material conversion, texture decoding, or draw submission is implemented here.
- Appearance visibility/material overrides are not yet included in the backend update contract.
- Texture ResourceIds are metadata references; resolving and uploading their bytes is the backend/asset-resource system's responsibility.
- Morph targets remain immutable asset data; this contract forwards direct and logical expression weights, leaving GPU morph buffer layout and shader strategy to the backend.
- The initial tests use a synthetic static triangle AvatarAsset to verify lifecycle and call routing. They do not prove real GLB/VRM import or rendering.
- RHI selection remains open pending an Overte-backed render prototype.

## Next integration gate

Antigravity must map these methods to real Overte renderer APIs and validate a real human GLB/VRM asset. If Overte requires a different ownership or update model, revise this contract before expanding it; do not leak Overte types into `avatar_asset` or `avatar_runtime`.
