# Avatar Core Migration Boundary Audit

**Status:** Milestone 1D-4 audit baseline  
**Audited branch:** `feature/on-core-foundation`  
**Audited HEAD:** `aa599b865e71c321979bc7ae4f24a4a4269bb017`  
**Scope:** Read-only architecture/API/dependency audit. No source or ABI changes are included in this milestone.

## 1. Executive decision

Do not move or rewrite the existing `avatar_core` implementation in one step. Keep the current `uvw::avatar_core` target, `uvw::avatar` namespace, public headers, and data representations intact while introducing `on_core` as the lower-level foundation.

The audited `avatar_core` is a domain module, not merely a collection of generic math utilities. Its skeleton topology, bind pose, canonical humanoid semantics, rig binding, and reference-pose rules belong to the Avatar domain. They should remain in the future Avatar layer (candidate target: `on_avatar_core`), while only genuinely generic primitives should be reused from `on_core`.

The safest eventual direction is a compatibility-preserving migration:
1. Make `avatar_core` consume `on::core` where semantics are exactly equivalent.
2. Keep source-compatible `uvw::avatar` names and the `uvw::avatar_core` target during transition.
3. Move implementation ownership and target naming only after downstream consumers and ABI expectations are explicitly handled.
4. Never substitute generic resource IDs for skeleton indices or canonical bone IDs.

## 2. Audited repository state

The branch HEAD was re-read before this audit. The following tracked structure exists:

- Public headers: 11 files under `source/avatar_core/include/uvw/avatar/`.
- Implementations: 8 files under `source/avatar_core/src/`.
- Tests: 2 Catch2 files under `source/avatar_core/tests/`.
- Schemas: 5 JSON schemas/data files under `source/avatar_core/schema/`.
- Build and package metadata: `CMakeLists.txt`, `README.md`, and a module-local `vcpkg.json`.

The public header set is:
- `MathTypes.hpp`
- `JointDefinition.hpp`
- `SkeletonDefinition.hpp`
- `HumanoidBone.hpp`
- `HumanoidMapping.hpp`
- `BindPose.hpp`
- `PoseBuffer.hpp`
- `SkeletonValidator.hpp`
- `CanonicalBoneTable.generated.hpp`
- `CanonicalBoneRegistry.hpp`
- `CanonicalReferencePose.hpp`

Implementations:
- `Transform.cpp`
- `SkeletonDefinition.cpp`
- `HumanoidMapping.cpp`
- `BindPose.cpp`
- `PoseBuffer.cpp`
- `SkeletonValidator.cpp`
- `CanonicalBoneRegistry.cpp`
- `CanonicalReferencePose.cpp`

Tests:
- `AvatarCoreTests.cpp`
- `CanonicalRegistryTests.cpp`

The generated header identifies `schema/canonical_bones.json` as its source of truth. The generator command/implementation was not established by this audit and must be located or specified before changing the schema/table workflow.

## 3. Type and ownership classification

| Existing type/API | Domain responsibility | Migration decision |
|---|---|---|
| `QuatXYZW`, `toQuatXYZW`, `fromQuatXYZW` | Explicit quaternion serialization boundary | Reuse/adapt `on::core::math::QuaternionXYZW` only after preserving normalization semantics and names through wrappers |
| `Transform` | Avatar local/model TRS operations, mirroring, blending, validation | Keep in Avatar domain; do not move into generic `on_core` |
| `JointIndex`, `kInvalidJointIndex` | Signed index into one skeleton's ordered joint arrays; invalid sentinel is -1 | Keep as `int32_t` domain index; never replace with `on::core::Id` or `ResourceId` |
| `JointDefinition` | Named joint, parent index, local bind transform | Avatar domain |
| `SkeletonDefinition` | Ordered topology, name lookup, duplicate-name tracking | Avatar domain |
| `HumanoidBone` | Legacy semantic enum, underlying `uint16_t` | Compatibility API; do not silently alias to BoneID |
| `HumanoidMapping` | Legacy HumanoidBone-to-JointIndex map | Retain as compatibility/interoperability layer until callers migrate |
| `BindPose` | Local bind transforms, model bind matrices, inverse bind matrices | Avatar deformation domain |
| `PoseBuffer` | Mutable local pose, FK, model matrices, skin matrices | Avatar pose/runtime boundary; remains separate from generic math |
| `ValidationResult`, `SkeletonValidator` | Skeleton domain validation | Avatar domain |
| `BoneID` | Canonical semantic rig identifier, currently `uint32_t` | Stable domain identifier; preserve numeric values and serialized representation |
| `BoneDefinition`, `CanonicalBones`, generated table | Canonical rig schema/data | Preserve generated data contract and versioning |
| `CanonicalBoneRegistry` | Lookup and canonical ID rules | Avatar domain |
| `CanonicalRigBinding` | Bidirectional canonical BoneID-to-actual JointIndex binding, plus custom bones | Avatar domain; its two identifier spaces must remain distinct |
| `RigCapabilities`, `MappingRole`, `CustomBoneRole`, `CustomBoneEntry` | Rig semantics and mapping/deformation capabilities | Avatar domain |
| `BodyProportionProfile`, `CanonicalReferencePose`, `ReferencePoseValidator` | Standardized reference pose and body-proportion calibration | Avatar domain; distinct from mesh BindPose |

### Identifier spaces that must not be conflated

- `JointIndex`: signed `int32_t`, array position within a particular skeleton, invalid value `-1`.
- `BoneID`: `uint32_t`, stable canonical semantic ID; `0` is invalid; custom IDs begin at `4096`.
- `HumanoidBone`: legacy `uint16_t` enum with its own ordinal values.
- `on::core` strong IDs / `ResourceId`: generic identity types with different semantics and serialization expectations.

A joint index may change when skeleton joints are reordered; a canonical BoneID must not. The existing tests explicitly exercise this separation. Replacing either with a generic ID would alter storage, lookup, or serialized compatibility.

## 4. Math overlap with on_core

The two modules currently expose overlapping GLM aliases and explicit quaternion serialization helpers:

- `uvw::avatar::MathTypes.hpp` exposes GLM-backed `Transform`, `QuatXYZW`, `toQuatXYZW`, and `fromQuatXYZW`.
- `on::core::math::Math.hpp` exposes GLM aliases and `QuaternionXYZW`, `toXYZW`, and `fromXYZW`.

This is a real duplication, but not a safe type-alias replacement yet. In particular, Avatar's `fromQuatXYZW(q, normalizeResult = true)` defaults to normalization, while `on::core::math::fromXYZW` constructs the quaternion without normalization. A mechanical substitution can change behavior.

Recommended narrow reuse:
- Use the same underlying GLM types and coordinate convention.
- Add compatibility wrappers in Avatar headers if adopting the core quaternion value type.
- Preserve Avatar's normalization default and serialized field order (`x,y,z,w`).
- Keep Avatar-specific `Transform` methods and validation in the Avatar module.

## 5. Build and dependency graph

Current CMake ownership observed:

- `source/CMakeLists.txt` adds `on_core`, `avatar_core`, `avatar_asset`, `avatar_runtime`, `avatar_import`, and `avatar_inspector`.
- `avatar_core` is a standalone C++20 static library, exports `uvw::avatar_core`, finds GLM, and links `glm::glm` publicly. It does not currently link `on::core`.
- `avatar_asset` adds `avatar_core` when `uvw::avatar_core` is absent and links `uvw::avatar_core` publicly.
- `avatar_runtime` ensures `avatar_asset` exists and links `uvw::avatar_asset` publicly.
- `avatar_core` tests use Catch2; its module-local vcpkg manifest lists GLM and Catch2. The workspace manifest also lists GLM and Catch2.
- `on_core` is C++20 and publicly links GLM; its test option has standalone/subdirectory defaults, and the workspace explicitly enables its tests.

Observed downstream coupling is substantial:
- `avatar_asset` public headers include Avatar Core types directly. `SkinningData.hpp` stores `uvw::avatar::JointIndex`; `AvatarAsset.hpp` exposes `CanonicalRigBinding`, `CanonicalReferencePose`, `SkeletonDefinition`, and `BindPose`.
- `avatar_import` public APIs expose `JointIndex`, `Transform`, `BoneID`, and `CustomBoneEntry` through its builder.
- `avatar_runtime` public APIs expose `JointIndex`, `BoneID`, `Transform`, and `PoseBuffer` through runtime pose state.
- Therefore, moving or renaming Avatar Core types affects multiple public module boundaries, not just the Avatar Core target itself.

## 6. ABI and compatibility risk

The current library is a static C++ library, and the public API exposes implementation-sensitive types:
- GLM vectors, quaternions, and matrices.
- STL strings, vectors, arrays, optional values, and unordered maps.
- Public structs containing those types.
- Classes whose private layout contains STL containers and booleans.
- Inline methods and constexpr constants in public headers.

No explicit stable binary ABI policy, export/versioning layer, or cross-toolchain ABI guarantee was identified in the audited module files. Treat ABI compatibility across compiler, standard-library, GLM, and build-configuration changes as **not guaranteed**.

Even without a formal stable ABI promise, source compatibility matters because downstream headers expose these types. Renaming namespace, target, type, enum underlying representation, sentinel values, member order, or public method signatures can break dependent modules and external consumers.

Do not:
- Rename `uvw::avatar` types in-place.
- Change `JointIndex` signedness or invalid sentinel.
- Renumber canonical `BoneID` values or change `BoneID` width.
- Replace `HumanoidBone` with `BoneID` without a compatibility adapter.
- Reorder public struct members or alter exposed GLM/STL members during the migration.
- Remove `uvw::avatar_core` before all dependent targets and external usage are migrated.

## 7. Test coverage and audit gaps

The two current test files cover core skeleton construction, transforms, bind pose, FK/skin matrices, invalid topology/transforms, legacy humanoid mapping, canonical registry counts/IDs, canonical binding, custom bones, reference pose, and selected migration/audit regressions.

Coverage demonstrated in the tracked tests includes:
- Parent-before-child topology and invalid parent ordering.
- Duplicate names and invalid transforms.
- Bind-pose identity skin matrices and FK behavior.
- Required humanoid bone mapping and duplicate assignment rejection.
- Canonical BoneID stability and decoupling from JointIndex ordering.
- Custom BoneID conflicts and legacy mapping interop.
- Reference-pose T-pose symmetry and allowing asymmetry for imported rigs.
- Reference pose not mutating BindPose/IBM.

Before a source migration, add explicit tests for:
1. Public compatibility headers and aliases compiling from a downstream-only target.
2. Quaternion wrapper equivalence, including normalized and non-normalized input.
3. Canonical table/schema consistency and reproducible generation.
4. Serialization round-trips for BoneID, JointIndex, and quaternion field order.
5. Build graph when each module is configured standalone and when included by the workspace.
6. The public headers of avatar_asset, avatar_import, and avatar_runtime against the intended compatibility facade.

This audit did not execute a new local build; the previously reported CI success applies to the latest `on_core` Milestone 1D-3 commit, not to a newly changed Avatar Core implementation.

## 8. Recommended migration sequence

### Phase A — Freeze and document contracts
- Keep this inventory as the baseline.
- Define which canonical BoneIDs are permanent serialized identifiers and how schema version changes are governed.
- Locate or create the canonical table generator and a CI check that fails on stale generated output.
- Record the public header/API surface used by downstream modules and any external SDK consumers.

### Phase B — Introduce narrow on_core reuse
- Link `uvw_avatar_core` privately or publicly to `on::core` only when its public headers actually require core headers; choose visibility deliberately.
- Reuse generic aliases/conversion helpers through source-compatible wrappers.
- Do not move `Transform`, skeleton, rig, bind pose, or pose buffer into `on_core`.
- Keep the existing `uvw::avatar_core` alias and all existing public include paths.

### Phase C — Establish the future Avatar module boundary
- Only after Phase B tests pass, introduce a candidate `on_avatar_core` target as the owner of Avatar-domain implementation.
- Preserve `uvw::avatar_core` as a compatibility CMake alias/target during a deprecation window.
- Preserve `uvw/avatar/*.hpp` forwarding headers and `uvw::avatar` source-level names while downstream modules migrate.
- Avoid duplicate compiled implementations; the compatibility target should forward/link, not compile a second copy.

### Phase D — Migrate dependers one at a time
Order:
1. `avatar_asset`
2. `avatar_import`
3. `avatar_runtime`
4. `avatar_inspector` and tests/tools

At each step, compile the public headers independently, run module tests, and verify no consumer includes implementation-private paths.

### Phase E — Deprecation only by explicit decision
- Remove compatibility names only after a documented breaking-change decision and a full consumer inventory.
- Keep canonical BoneID and serialized schema compatibility independently of C++ namespace/target changes.

## 9. Exit criteria for Milestone 1D-4

This audit is complete as a read-only baseline when:
- The public header, implementation, schema, test, and CMake inventories are recorded.
- Identifier and domain ownership boundaries are explicit.
- Downstream module coupling is documented.
- ABI risks and required compatibility behavior are listed.
- A staged migration path exists without changing current code.

**No Avatar Core source, public header, schema, test, or CMake target is modified by this audit document.**


## 10. Follow-up implementation: generated registry and public API guard

The initial audit noted that the generated table's generator had not been located. Follow-up work established that no generator script was tracked, so a reproducible generator was added:

- Source of truth: `source/avatar_core/schema/canonical_bones.json`.
- Generator: `source/avatar_core/tools/generate_canonical_bones.py`.
- Generated output: `source/avatar_core/include/uvw/avatar/CanonicalBoneTable.generated.hpp`.
- `generatorVersion` is now explicit in the JSON source.
- `--check` validates schema invariants and compares generated output byte-for-byte without modifying the working tree.

The generator validates unique IDs and names, valid C++ identifiers, Core/Extended ID ranges, required-field types, finite three-component reference vectors, known parent and symmetry references, reciprocal symmetry pairs, and the 15-required-Core-bone invariant.

The registry contains **64** entries (not 56 as the previous README stated), with 15 required Core entries. The README count has been corrected. No BoneID values or canonical rig data were renumbered or otherwise changed.

A downstream-style compile/run guard was added as `uvw_avatar_core_api_compatibility`:
- Includes the complete public Avatar Core header set.
- Pins `JointIndex=int32_t`, `BoneID=uint32_t`, the legacy `HumanoidBone:uint16_t`, and their invalid/custom sentinels.
- Pins representative stable canonical BoneIDs and the 64-entry table size.
- Verifies the existing `fromQuatXYZW()` default normalization behavior and the explicit non-normalizing overload.

The Avatar Core CI now has dedicated standalone build/test jobs for Windows/MSVC 2022, Linux/GCC 12, and Linux/Clang 15, in addition to the canonical schema/generated-header check. The schema check has passed on the workflow run that included the new generator. The complete Avatar Core compiler matrix is pending on the latest branch revision at the time of this update.

These follow-up changes add generator tooling, tests, CI, and documentation only. They do not change the existing `uvw::avatar` namespace, `uvw::avatar_core` target, public type layouts, identifier representations, or runtime behavior.
