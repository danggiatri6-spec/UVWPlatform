# Avatar Downstream Dependency and API Boundary Audit

**Status:** Milestone 1D-5 audit baseline  
**Branch:** feature/on-core-foundation  
**Audited HEAD:** 02fd076ba9afdcd140b86c5ab8f04cd17babd808  
**Scope:** Read-only inspection of avatar_asset, avatar_import, and avatar_runtime public headers, implementation entry points, and CMake dependency declarations. No source/API/ABI changes are included.

## 1. Executive decision

Do not create or migrate to on_avatar_core yet. The three downstream modules expose Avatar Core types through their own public APIs and data layouts. A target rename or namespace migration would therefore be a multi-module public API change, not an internal CMake cleanup.

Keep the current dependency direction:

```text
on_core (foundation; no Avatar domain ownership)
  -> avatar_core (skeleton, canonical rig, bind pose, pose buffer)
    -> avatar_asset (immutable imported/native asset data)
      -> avatar_runtime (per-instance mutable state and evaluation)

avatar_import (constructs avatar_asset using avatar_core semantics)
```

The import module is a producer of avatar_asset; runtime is a consumer. The current workspace CMake order adds runtime before import because import tests link runtime. That ordering is not yet fully reflected in the import module's standalone CMake contract (see §6).

## 2. Public dependency matrix

| Module | Publicly exposes Avatar Core types? | Public dependency | Main boundary |
|---|---|---|---|
| avatar_asset | Yes | uvw::avatar_core | Static, renderer-agnostic asset model |
| avatar_import | Yes, through builder signatures and returned asset | uvw::avatar_asset (transitively Avatar Core) | Format adapters and asset construction |
| avatar_runtime | Yes, directly and through asset types | uvw::avatar_asset (transitively Avatar Core) | Per-instance mutable state and evaluation |

### 2.1 avatar_asset

Observed public contract:
- AvatarAsset.hpp directly includes BindPose.hpp, CanonicalBoneRegistry.hpp, CanonicalReferencePose.hpp, and SkeletonDefinition.hpp.
- AvatarAsset stores CanonicalRigBinding, CanonicalReferencePose, SkeletonDefinition, and BindPose as public members.
- SkinningData.hpp stores uvw::avatar::JointIndex in every SkinInfluence; its documentation explicitly distinguishes skeleton-local JointIndex from canonical BoneID.
- Mesh/material/appearance data use GLM and STL value types. No renderer/GPU object is part of these asset structures.
- Asset data includes variable-influence CSR skinning, morph target deltas, logical expressions, material semantics, texture references, clothing fit references, hidden-face groups, and extension values.

CMake links uvw_avatar_asset PUBLIC to uvw::avatar_core. This is appropriate: downstream users of the public asset headers need Avatar Core include paths and link requirements.

Migration implication: Avatar Core cannot be replaced by a private dependency of avatar_asset; its types are part of the public AvatarAsset layout and header contract.

### 2.2 avatar_import

Observed public contract:
- AvatarAssetBuilder.hpp accepts Avatar Core Transform, JointIndex, BoneID, and CustomBoneEntry.
- ImportDiagnostics.hpp returns std::shared_ptr<const uvw::asset::AvatarAsset>.
- IAvatarImporter.hpp defines the importer interface and a memory-import entry point.
- Concrete adapters include GLB/VRM and OBJ importers; mock VRM/glTF/SL Bento importers remain available for deterministic tests.
- GlbVrmImporter.cpp contains an in-module JSON parser and binary accessor decoding rather than declaring a third-party glTF parser dependency in this module's CMake file.
- The inspected GLB skinning path reads JOINTS_0 and WEIGHTS_0. The asset representation itself supports variable influence counts, but the inspected importer path only collects the first four influences from that attribute set.

CMake links uvw_avatar_import PUBLIC to uvw::avatar_asset. This correctly propagates the asset and Avatar Core public dependencies.

Migration implication: the importer is not an isolated file-format utility. Its builder API and result types couple it to the current Avatar Core and Asset contracts. Any future compatibility facade must preserve these signatures until importer consumers are migrated.

### 2.3 avatar_runtime

Observed public contract:
- AvatarInstance owns a shared read-only AvatarAsset and per-instance mutable pose, morph, and appearance state.
- RuntimePoseState exposes JointIndex, BoneID, Avatar Transform, and PoseBuffer.
- AvatarRuntimeCapabilities exposes RigCapabilities and derives runtime feature flags from CanonicalRigBinding, skinning, morphs, expressions, and appearance.
- AnimationClip stores tracks keyed by stable canonical BoneID, deliberately distinct from skeleton-local JointIndex.
- AvatarSaveData uses AvatarOrigin from the Asset module and persists morph/expression weights and version identifiers.
- AvatarInstanceId is a separate runtime uint64_t identity domain; it is not a skeleton index or canonical bone identifier.
- RuntimeAppearanceState contains external per-instance skin/material overrides and does not mutate the shared asset.

CMake links uvw_avatar_runtime PUBLIC to uvw::avatar_asset. Avatar Core remains a transitive public dependency through Asset.

Migration implication: Runtime's public API is strongly coupled to both Asset and Avatar Core. Preserve the immutable asset / mutable instance separation; do not move runtime state into avatar_asset or generic on_core.

## 3. Identifier and ownership boundaries

| Identifier | Current meaning | Owner |
|---|---|---|
| JointIndex | Signed index into one deform skeleton's joint arrays; invalid is -1 | Avatar Core |
| BoneID | Stable canonical semantic bone ID; invalid is 0 | Avatar Core |
| HumanoidBone | Legacy semantic enum with its own uint16 representation | Avatar Core compatibility surface |
| AvatarInstanceId | Runtime instance identity, uint64 | Avatar Runtime |
| ResourceId | Asset resource identity currently represented as string | Avatar Asset |

No one of these is a safe substitute for another. In particular, a BoneID is stable across differing skeleton joint order, while a JointIndex is only meaningful for one concrete skeleton.

## 4. Confirmed dependency and layering observations

1. avatar_asset is the data contract between importers, runtime, and later asset serialization/storage. It is renderer-agnostic and stores CPU-side geometry and semantic data.
2. avatar_import constructs an AvatarAsset through AvatarAssetBuilder, then validates it through AvatarAssetValidator.
3. avatar_runtime receives a shared const asset and creates independent mutable runtime state. The code inspected preserves this distinction.
4. avatar_runtime has no direct CMake link to avatar_import; runtime can consume assets created by any producer.
5. The workspace adds modules in this order: on_core, avatar_core, avatar_asset, avatar_runtime, avatar_import, avatar_inspector.
6. The module-local CMake files recursively add only their immediate lower-level dependencies. The import test has an additional dependency on the runtime target.

## 5. Compatibility requirements before any migration

- Keep uvw::avatar_core, uvw::avatar, and the current public include paths available during transition.
- Preserve the public member types and layout of AvatarAsset, including the Avatar Core skeleton/rig/pose members.
- Preserve SkinInfluence::jointIndex as JointIndex; do not store canonical BoneID there.
- Preserve builder signatures that accept Avatar Core types, or introduce explicit overloads/adapters before deprecating them.
- Preserve AnimationClip track keys as canonical BoneID; resolve to a runtime instance's JointIndex only during evaluation.
- Preserve the read-only shared asset and mutable per-instance runtime-state boundary.
- Keep AvatarInstanceId independent from Avatar Core identifiers.
- Do not change any of these public structures merely to make the namespace or CMake target names look uniform.

## 6. Build-system finding requiring follow-up

The workspace currently adds avatar_runtime before avatar_import, so the import test's link to uvw::avatar_runtime resolves in the workspace build.

However, source/avatar_import/CMakeLists.txt only ensures uvw::avatar_asset exists. It does not ensure uvw::avatar_runtime exists, even though uvw_avatar_import_tests links that target. Since UVW_AVATAR_IMPORT_BUILD_TESTS defaults to ON, configuring avatar_import standalone with tests enabled can fail unless the parent project has already added runtime.

Recommended correction in a separate small CMake-only change:
- If the intended standalone import test is an integration test of importer plus runtime, add runtime conditionally when uvw::avatar_runtime is absent; or
- split the runtime-dependent integration test from the import-only unit test and make the standalone dependency explicit.

Do not silently remove the runtime link from the test: that would reduce its current integration coverage. Add a CI configure/build/test job for standalone avatar_import after choosing the intended contract.

## 7. Import coverage gaps to address before calling the pipeline production-ready

These are implementation follow-up items, not reasons to change the Asset data model:
- The GLB importer path inspected reads JOINTS_0 / WEIGHTS_0 and gathers at most four influences per vertex. Add coverage for additional influence sets where present, or explicitly document and diagnose the supported subset.
- The importer uses a custom in-module JSON parser/accessor path. Add adversarial malformed-container, accessor-boundary, sparse-accessor, alignment, and resource-limit tests before relying on it for untrusted uploads.
- Add conformance fixtures for glTF 2.0 and VRM versions actually claimed by the adapter, including coordinate conversion, node hierarchy, skin joint remapping, morph targets, materials/textures, and extension preservation.
- Keep OBJ's static-geometry behavior distinct from a rigged Avatar import; OBJ alone does not provide the skeleton/skin contract needed for retargeted animation.

The current evidence is not sufficient to claim full glTF/VRM specification coverage. This audit does not infer support for uninspected extensions or optional glTF features.

## 8. Recommended next sequence

1. Resolve the avatar_import standalone CMake test dependency explicitly and add CI coverage.
2. Add downstream public-header compile tests for Asset, Import, and Runtime, independent of their internal test suites.
3. Add importer conformance/security fixtures, starting with GLB accessor validation and influence-set coverage.
4. Add serialization/API compatibility tests for AvatarAsset and AvatarSaveData before freezing their schema.
5. Only then draft the on_avatar_core compatibility-facade design. Do not move implementation or change ABI as part of this audit.

## 9. Audit limitations

- This is a source/CMake inspection of the current GitHub branch, not a local build or a complete runtime execution audit.
- The CI evidence available for the audited HEAD confirms on_core, avatar_core, and canonical bone schema jobs. It does not establish standalone CI coverage for avatar_asset, avatar_import, or avatar_runtime.
- No local K:\\UVW build was performed.
- No Avatar Core, Asset, Import, or Runtime public API, ABI, schema, or runtime behavior was changed in this audit.
