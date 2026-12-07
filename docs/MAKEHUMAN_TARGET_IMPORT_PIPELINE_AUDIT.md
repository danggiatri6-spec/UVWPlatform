# MakeHuman Target Import Pipeline Audit

> Status: **AUDIT / PROPOSAL — NOT APPROVED**
> Scope: repository code audit on `main`; no MakeHuman binary target corpus was imported or converted in this change.

## 1. Executive finding

The repository currently has a Morph target data model and an asset-builder insertion point, but the real GLB/VRM importer does not import glTF mesh morph targets. The repository also has no MakeHuman `.target` / `.mhm` parser, target-pack reader, or MakeHuman-to-UVW conversion tool in the audited source tree.

Therefore:
- the existence of `MorphTargetData` is not evidence that imported assets populate it;
- the 34 Ara3DGen face/viseme targets documented in the candidate audit are not currently demonstrated as imported by UVW;
- the 606 MakeHuman targets are build-time source targets in the Ara3DGen workflow, not 606 runtime delta arrays already available to UVW;
- no claim of 110+ working appearance sliders is justified by current importer code.

## 2. Code evidence from `main`

### 2.1 Morph data model exists

- `source/avatar_asset/include/uvw/asset/MorphTargetData.hpp` defines `MorphTargetData`, including `morphId`, category, vertex position deltas, normal deltas and tangent deltas.
- `AvatarAsset.hpp` stores `std::vector<MorphTargetData> morphTargets`.
- `AvatarAssetBuilder.cpp` exposes `addMorphTarget(...)`.

These are storage/building primitives. They do not provide a file-format parser or prove any real asset morph data is populated.

### 2.2 GLB/VRM importer currently omits morph target decoding

In `source/avatar_import/src/GlbVrmImporter.cpp`, the primitive import path reads:
- `POSITION`;
- `NORMAL`;
- `TEXCOORD_0`;
- `JOINTS_0` and `WEIGHTS_0`;
- indices and material assignment.

The audited importer contains no access to glTF primitive `targets[]`, no decoding of target POSITION/NORMAL/TANGENT accessors, and no handling of mesh/node default morph `weights` or target names in `mesh.extras.targetNames`.

The importer test `source/avatar_import/tests/AvatarImportTests.cpp` constructs a minimal skinned GLB and asserts skeleton/skinning import. It contains no morph target fixture or assertion.

### 2.3 No MakeHuman-specific importer found

The audited `source/avatar_import` tree contains:
- `GlbVrmImporter`;
- `ObjImporter`;
- mock importers;
- common `IAvatarImporter` / `AvatarAssetBuilder`.

No MakeHuman target parser, `.target` reader, `.mhm` parser, `targets.pack` reader, or MakeHuman export adapter was found in the audited `main` source tree. This is a repository-tree finding, not a claim about tools outside this repository.

## 3. Important distinction: source targets vs runtime morph deltas

A MakeHuman target is a source-side deformation instruction. UVW runtime `MorphTargetData` is bound to a specific mesh vertex order (1:1 vertex order, as documented in its header).

A converter must therefore produce, for each target:
- a stable UVW morph ID and category;
- the exact source mesh identity and topology/vertex-order identity;
- one position delta per target mesh vertex;
- optional normal/tangent deltas only when generated and validated;
- explicit default/min/max weight and provenance;
- diagnostics for missing, incompatible, or rejected targets.

A target definition must never be attached to a mesh solely because vertex counts happen to match.

## 4. Required offline conversion pipeline

The following is a proposed pipeline, not an implemented feature.

1. **Acquire and pin source inputs**
   - Pin the exact MakeHuman source revision and target corpus revision.
   - Record per-file license, origin, checksum and any redistribution restrictions.
   - Record Ara3DGen generator revision/configuration separately from MakeHuman source assets.
2. **Build canonical source meshes**
   - Generate Female and Male base meshes independently using the same declared generator settings.
   - Export deterministic mesh snapshots including positions, topology, vertex order, UVs, material groups and skeleton.
   - Store a topology fingerprint; do not assume Female and Male share vertex indexing.
3. **Resolve target definitions**
   - Parse the source target format with a versioned parser.
   - Resolve each target's sparse vertex offsets against its exact source mesh.
   - Reject out-of-range indices, duplicate/conflicting entries, non-finite deltas and unknown target syntax with explicit diagnostics.
4. **Generate UVW runtime deltas**
   - Convert source offsets into absolute per-vertex deltas against the matching base mesh.
   - Preserve Female and Male target sets separately unless an explicit verified topology correspondence exists.
   - Do not use nearest-point projection as a substitute for same-topology target conversion.
5. **Map to appearance parameters**
   - Keep source target IDs distinct from user-facing parameter IDs.
   - Define a versioned mapping from normalized parameter values to one or more source targets, including combination rules and constraints.
   - Keep permanent body/face morphology separate from dynamic expression/viseme channels.
6. **Validate and package**
   - Validate vertex count, topology fingerprint, finite values, bounds, target category, weight range and deterministic output.
   - Add golden tests for representative single targets, combinations, zero/default weights and Female/Male separation.
   - Emit an auditable manifest with source hashes, licenses, generator settings, target counts, rejected-target diagnostics and output hashes.
7. **Runtime integration**
   - Load the generated data through the common AvatarAsset path.
   - Keep runtime format-independent: no MakeHuman-specific branch in Morph evaluation.
   - Preserve the project's default texture ceiling of 2048x2048; this target conversion must not depend on increasing texture resolution.

## 5. Acceptance gates before claiming 606 targets or 110+ sliders

- [ ] Exact source target corpus is present, version-pinned and license-audited.
- [ ] Female and Male base mesh topology fingerprints are recorded independently.
- [ ] Parser reports source target count and successfully decoded count; no silent drops.
- [ ] Every emitted target has a matching mesh identity and exactly one delta per vertex.
- [ ] Target deltas are finite and pass bounds/topology checks.
- [ ] Representative deformations are visually and numerically validated.
- [ ] Parameter-to-target mapping covers the approved appearance catalog, not merely the raw source target list.
- [ ] Parameter combination, limits, default 0.5 and network uint16 quantization are tested against the approved product specification.
- [ ] Runtime evaluation remains format-independent and separates persistent morphology from expressions.
- [ ] Generated manifest and reproducible conversion instructions are committed.

## 6. Immediate implementation order

1. Implement and test glTF morph-target import first. It is a general-purpose capability required by standard GLB/VRM assets, not a MakeHuman special case.
2. Add a standalone offline MakeHuman target converter as a tool under the import/build pipeline, not inside the runtime.
3. Generate separate Female and Male morph packages from the pinned source meshes.
4. Only after the real corpus is available, produce the 110+ parameter mapping and visual QA report.

## 7. Explicit non-claims

This audit does not establish that:
- all 606 targets are valid, licensed for redistribution, or useful to UVW;
- all 606 can be exposed as user-facing sliders;
- the 34 Ara3DGen expressions cover ARKit 52;
- Female and Male targets can share delta arrays;
- a target parser or converter has been implemented;
- any real MakeHuman target has been loaded into UVW runtime.

## 8. Audited paths

- `source/avatar_asset/include/uvw/asset/MorphTargetData.hpp`
- `source/avatar_asset/include/uvw/asset/AvatarAsset.hpp`
- `source/avatar_import/include/uvw/import/IAvatarImporter.hpp`
- `source/avatar_import/src/GlbVrmImporter.cpp`
- `source/avatar_import/src/AvatarAssetBuilder.cpp`
- `source/avatar_import/tests/AvatarImportTests.cpp`
- `docs/ARA3DGEN_AVATAR_AUDIT.md`

