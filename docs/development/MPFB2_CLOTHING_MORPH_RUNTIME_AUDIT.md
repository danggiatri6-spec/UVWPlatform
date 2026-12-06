# MPFB2 Clothing Morph / Refit Runtime Audit

**Branch:** feature/mpfb2-glb-morph-import  
**Audited HEAD:** e1e5cf57e38b62cce2f6bb1b2a0f1502266cbc96  
**Scope:** source-level audit and architecture decision; no runtime code changed in this audit.

## 1. Executive decision

UVW already has the essential three-stage garment deformation path:

1. Evaluate body Morph Target deltas against the immutable body mesh.
2. Refit each garment from the morphed body surface using its MHCLO-derived ClothingFitBinding, then add garment-local Morph Target deltas.
3. Rebuild garment normals/tangents and run the garment's own skinning weights through the common RuntimeMeshDeformer.

This is the correct high-level order. Body Morph deltas are inputs to garment fitting; they must not be added a second time to garment vertices. Skinning is a later pose-space operation and must not feed back into the MHCLO fit.

The current implementation is a per-call evaluator, not yet a complete production clothing system: it has no frame-level dependency scheduler/cache, no automatic garment-local morph synthesis, no runtime z-depth ordering, and no complete MPFB2 non-bone mask-group semantics. Keep the existing separation and close those gaps deliberately rather than introducing a second clothing deformation stack.

## 2. Current UVW call graph

### 2.1 Body morph evaluation

- AvatarInstance::evaluateMorphDeltas(meshIndex) delegates to RuntimeMorphEvaluator::evaluateMeshDeltas.
- RuntimeMorphEvaluator starts from each target's runtime/default weight, applies expression bindings, clamps to each target's min/max, and accumulates position, normal and tangent deltas for that mesh.
- AvatarInstance::evaluateDeformedMesh passes those deltas and the current pose skin matrices to RuntimeMeshDeformer::evaluate.
- RuntimeMeshDeformer applies Morph deltas to the bind-space mesh vertex first, then applies the mesh's skinning influences and pose matrices.

Relevant files:
- source/avatar_runtime/src/AvatarInstance.cpp
- source/avatar_runtime/src/RuntimeMorphEvaluator.cpp
- source/avatar_runtime/src/RuntimeMeshDeformer.cpp

### 2.2 Garment fit evaluation

AvatarInstance::evaluateClothingPositions(itemId, fitIndex):

1. Finds the matching AppearanceEntry and ClothingFitBinding.
2. Evaluates Morph deltas for fit.bodyMeshIndex.
3. Calls ClothingFitEvaluator::evaluateClothingMesh with those body deltas.

The evaluator:
- validates body/garment mesh indices and topology identity/fingerprint;
- computes each MHCLO scale factor from the current morphed body reference-vertex pair distance divided by the stored source reference distance;
- computes the garment anchor from the three body vertices and barycentric weights;
- applies the original MHCLO object-space offset with the component scale factors;
- preserves the UVW-authored surface-frame and normal-offset paths as separate supported offset modes;
- builds output privately and publishes only after all vertices succeed.

The fit is always recomputed from immutable MeshData positions plus current body Morph deltas. It does not consume previously fitted garment output and therefore does not accumulate drift across repeated slider changes.

Relevant files:
- source/avatar_runtime/src/ClothingFitEvaluator.cpp
- source/avatar_runtime/src/AvatarInstance.cpp

### 2.3 Garment local morph and pose deformation

AvatarInstance::evaluateClothingDeformedMesh:

1. Resolves the garment fit binding.
2. Obtains fitted garment positions from evaluateClothingPositions.
3. Evaluates Morph Target deltas belonging to the garment mesh.
4. Adds garment-local position deltas exactly once to the fitted positions.
5. Converts the combined result back to a delta from the immutable garment base positions for the shared deformer.
6. Rebuilds normals from the combined refitted geometry and rebuilds UV0 tangent directions when the required source streams exist.
7. Calls RuntimeMeshDeformer::evaluate with the garment mesh's skin matrices and clothing skinning weights.

This is internally consistent: the common deformer reconstructs the exact combined fitted+morphed geometry from base positions plus the synthesized delta, then skins it. The garment's MHW/interpolated skinning data is not used to fit the garment to the body.

Relevant files:
- source/avatar_runtime/src/AvatarInstance.cpp
- source/avatar_runtime/src/RuntimeMeshDeformer.cpp

## 3. MPFB2 semantics checked against upstream source

The upstream comparison is pinned to MPFB2 commit 3dd4b202ab5c2f1ac47e391d89302e0258ca3803, principally:
- src/mpfb/services/clothesservice.py
- src/mpfb/services/humanservice.py
- docs/services/clothesservice.md
- docs/ui/apply_assets/loadclothes.md

### 3.1 Body targets and refit are separate operations

MPFB2 ClothesService.fit_clothes_to_human explicitly creates a temporary body Shape Key with from_mix=True, because the MHCLO mapping positions describe the pre-target/reference mesh while fitting needs the body after all active Shape Keys have been combined. It then uses those mixed body coordinates to fit each garment vertex.

MPFB2 HumanService.refit iterates related equipped mesh assets and invokes the clothing fit operation after target changes. Its documented refit also repositions/refits rig and sub-rigs. This is an explicit refit operation, not an assumption that clothing vertices automatically inherit body Shape Keys.

UVW's runtime equivalent is to evaluate current body Morph deltas and feed the resulting positions to ClothingFitEvaluator on demand.

### 3.2 MHCLO vertex mapping and offsets

MPFB2 garment position is the weighted sum of the three mapped body vertices plus an object-space offset. UVW's barycentric anchor and retained source offset reproduce this model.

The upstream Blender-space offset component order is:
- X: offset.x * x_size
- Y: offset.y * z_size
- Z: offset.z * y_size

Because the MHCLO file uses MakeHuman Y-up and UVW's parser converts its offset basis, UVW's MakeHuman-basis component scale association is X→x_scale, Y→y_scale, Z→z_scale. The source reference pair distances are evaluated on the corresponding Blender X/Z/Y axes. The current UVW implementation stores an explicit coordinateAxis for each reference and applies the resulting component-wise scale to the retained source offset; this is preferable to relying on variable names or an implicit axis swap.

MPFB2 initializes scale factors from the object's scale_factor and replaces them with axis ratios when MHCLO scale records are present. UVW currently uses unit factors when axis references are absent. Confirm that supported UVW imports normalize asset/object scale before relying on this difference; if non-unit source scale is a supported input, add an explicit serialized global scale reference rather than silently applying Blender object transforms at runtime.

### 3.3 Clothing Shape Keys

MPFB2's fit routine handles clothing meshes with Shape Keys by editing the Basis geometry while retaining the clothing's other keys. This means body refit changes the garment's base fit, while garment-authored Shape Keys remain a distinct deformation layer.

UVW's equivalent contract is:
- MHCLO fit output is the garment's current fitted Basis.
- UVW garment-local Morph Targets are additive deltas from the immutable imported garment basis.
- Any desired body-slider-specific garment response must be authored/imported as garment-local Morph Targets or represented by an explicit future body-to-garment morph-transfer mapping. It is not synthesized by the current MHCLO fit binding.

### 3.4 MHW weights

MHCLO fitting and MHW pose weights are different responsibilities:
- MHCLO maps garment rest geometry to the current body shape.
- Body weights are interpolated to garment vertices during import when available.
- MHW sidecars replace per-joint groups according to their ordered layers.
- The resulting garment weights drive later skeletal pose deformation.

Do not reapply body weights as a geometric fit and do not run MHCLO against skinned body vertices. UVW's builder-time weight interpolation/override path and runtime fit-then-skin path preserve this separation.

### 3.5 delete_verts

MPFB2's conservative mask removes vertices belonging to partially covered faces from the deletion group. The remaining group therefore covers only complete faces. UVW's importer converts this to topology-bound triangle index ranges and runtime builds a derived hidden-triangle mask. Keep the original body mesh/topology intact; visibility masking is preferable to destructive vertex deletion.

### 3.6 z_depth

The upstream MHCLO field is a garment draw-order hint, not a vertex deformation input. UVW currently preserves MHCLO metadata in the appearance extension data but does not expose a first-class runtime ordering key or sort garment draw submissions by it. Do not mix it into fit math. Add an explicit optional layerOrder/render-order field to the native appearance contract when render submission ordering is implemented, with MHCLO z_depth mapped at import time.

## 4. Required evaluation contract

The logical dependency order must remain:

Morph parameters and expression bindings
  -> Body Morph Evaluation in bind space
  -> Body pre-skin geometry snapshot
  -> Clothing Fit Evaluation using morphed body positions and MHCLO binding
  -> Garment-local Morph deltas
  -> Garment normal/tangent rebuild
  -> Per-mesh skeletal skinning
  -> Render-ready mesh streams

Body and garment are independently skinned from their own bind-space geometry and their own weights. The garment fit consumes body Morph positions, never body skinned positions. The body render path and garment render path converge only at the common skinning/deformation stage.

## 5. Import-time versus runtime responsibilities

| Data / operation | Import or build time | Runtime |
|---|---|---|
| MHCLO basemesh/topology identity | Parse, resolve and validate | Validate binding against target mesh |
| MHCLO three-vertex mapping | Resolve source indices to UVW render-vertex indices; store barycentric mapping | Evaluate barycentric anchor from current body Morph positions |
| MHCLO offset | Convert coordinate basis and retain original offset | Apply component-wise axis scale and offset |
| x/y/z scale references | Resolve source vertex pairs and store reference distances/axis identity | Compute current/reference ratios from morphed body positions |
| Body Morph Targets | Import immutable deltas and semantic/category metadata | Evaluate active weights |
| Garment Morph Targets | Import immutable garment-local deltas | Add once after MHCLO fit |
| Garment skin weights | Interpolate body weights; apply ordered MHW replacement layers; normalize/validate | Apply garment pose skin matrices |
| delete_verts | Convert conservative complete-face selection to topology-bound hidden index ranges | Build visibility mask; never mutate topology |
| z_depth | Preserve parsed metadata | Future renderer consumes explicit layer order; currently not implemented |

## 6. Gaps and decisions

### P0 — Preserve current order; add regression coverage

Add/retain tests proving:
- changing body Morph weight changes fitted garment positions;
- returning the body Morph weight to zero returns the exact original fitted result (no accumulated offset);
- repeated evaluation at identical state is deterministic;
- garment-local Morph delta is applied once after fitting;
- body skinning/pose changes do not alter the MHCLO fit anchor;
- garment skinning happens after fit and garment Morph;
- invalid body topology or scale metadata leaves caller output unchanged;
- X/Y/Z scale references map to the correct MakeHuman coordinate components;
- garments with and without MHCLO axis references behave deterministically.

### P1 — Runtime scheduling and caching

**Implemented:** `RuntimeMorphState` now exposes a monotonic revision for Morph Target and expression mutations. `AvatarInstance` caches per-mesh Morph delta buffers by that revision, so multiple clothing fit bindings referencing the same body mesh reuse the same body Morph evaluation. Cache ownership is per instance; shared `AvatarAsset` remains immutable. Cache entries contain Morph deltas only, never fitted or skinned positions. Morph revision changes invalidate old entries, and move/destroy lifecycle handling is covered in the implementation.

**Still deferred:** a frame-scoped pre-skin body-position snapshot and fitted-garment result cache. These should be introduced only after profiling demonstrates that barycentric fit evaluation, rather than repeated body Morph accumulation, is a material cost. Any future cache must include asset/fit-binding identity and garment Morph revision and must never use skinned body positions as fit inputs.

### P1 — Global scale parity

**Import contract now made explicit:** the GLB importer accepts only identity transforms on mesh nodes and their ancestors, and rejects a source mesh referenced by multiple nodes. Mesh object transforms must be baked into exported geometry. This prevents non-unit node scale or translation from being silently dropped. OBJ import reads the source `v` coordinates directly and has no scene-node transform to apply.

**Remaining MPFB2 limitation:** MPFB2's `scale_factor` is a Blender object property and is not recoverable from an ordinary MHCLO text file when no axis scale references are present. UVW therefore uses unit offset factors in that case; it must not guess the missing value from renderer transforms. Full parity requires the producing pipeline to bake object scale before export or provide explicit versioned source-scale metadata. The MHCLO axis-reference path remains the authoritative runtime scale path when all three references are present.

### P1 — Garment morph authoring contract

Document Morph Target position deltas as deltas from the immutable imported garment basis. A body Morph does not automatically create a garment Morph. If future automatic transfer is required, implement it as an explicit, versioned mapping/transfer asset and evaluate it after base MHCLO fit but before skinning.

### P2 — Appearance ordering

Promote MHCLO z_depth into a typed optional appearance render-order property. Resolve stable ties with deterministic slot/item ordering. Keep the source value in metadata for round-trip compatibility. This belongs to render submission/appearance ordering, not ClothingFitEvaluator.

### P2 — Non-bone MHW groups

Continue preserving non-bone MHW groups losslessly. Do not interpret mhmask-preserve-volume, mhmask-subrig, or other mask groups until their semantics and UVW equivalents are independently specified and tested.

## 7. Explicit non-goals for this stage

- No cloth physics or dynamic simulation.
- No automatic collision repair or arbitrary geometric shrink-wrap.
- No automatic synthesis of garment Morph Targets from body Morph Targets.
- No destructive body topology edits.
- No Vulkan/render-backend changes.
- No full interpretation of all MPFB2 vertex groups.

## 8. Acceptance boundary

This audit is source-level only. It does not claim local compilation, unit-test execution, visual validation with real MPFB2 garments, or production performance measurements. The regression suite includes body-Morph refit invalidation, exact restoration to the base fit after reset, and garment-local Morph application exactly once. The GLB importer now has regression coverage for rejecting non-identity mesh-node scale/translation and multiple mesh-node instances. The next implementation batch should extend real-asset and Viewer validation; explicit render ordering remains a separate renderer/appearance contract change. Full local Debug/Release/CTest remains for the agreed centralized Antigravity acceptance pass.

## 9. Source links

- UVW audited commit: https://github.com/danggiatri6-spec/uvw/commit/e1e5cf57e38b62cce2f6bb1b2a0f1502266cbc96
- UVW AvatarInstance: https://github.com/danggiatri6-spec/uvw/blob/e1e5cf57e38b62cce2f6bb1b2a0f1502266cbc96/source/avatar_runtime/src/AvatarInstance.cpp
- UVW ClothingFitEvaluator: https://github.com/danggiatri6-spec/uvw/blob/e1e5cf57e38b62cce2f6bb1b2a0f1502266cbc96/source/avatar_runtime/src/ClothingFitEvaluator.cpp
- UVW RuntimeMorphEvaluator: https://github.com/danggiatri6-spec/uvw/blob/e1e5cf57e38b62cce2f6bb1b2a0f1502266cbc96/source/avatar_runtime/src/RuntimeMorphEvaluator.cpp
- UVW RuntimeMeshDeformer: https://github.com/danggiatri6-spec/uvw/blob/e1e5cf57e38b62cce2f6bb1b2a0f1502266cbc96/source/avatar_runtime/src/RuntimeMeshDeformer.cpp
- MPFB2 ClothesService pinned: https://github.com/makehumancommunity/mpfb2/blob/3dd4b202ab5c2f1ac47e391d89302e0258ca3803/src/mpfb/services/clothesservice.py
- MPFB2 HumanService pinned: https://github.com/makehumancommunity/mpfb2/blob/3dd4b202ab5c2f1ac47e391d89302e0258ca3803/src/mpfb/services/humanservice.py
- MPFB2 ClothesService docs pinned: https://github.com/makehumancommunity/mpfb2/blob/3dd4b202ab5c2f1ac47e391d89302e0258ca3803/docs/services/clothesservice.md

## 10. Follow-up implementation — GLB source-scale safety

After the audit baseline, `GlbVrmImporter` gained a fail-closed scene-node preflight. The importer rejects non-identity TRS or matrix transforms on mesh nodes and their ancestors, as well as multiple node instances of one source mesh. The GLB importer tests now cover non-unit scale, translation, matrix scale, and repeated mesh references. The matching source-topology contract documents that exporters must bake object transforms before export.

This closes the silent-transform-loss part of the scale question; it does not recover MPFB2's Blender-only `scale_factor` when that value is absent from both the MHCLO text and exported geometry. When no MHCLO axis scale references exist, UVW continues to use unit offset factors. Full parity requires baked source geometry or explicit future versioned source-scale metadata.

Validation boundary: these are source changes and regression tests authored remotely. They have not been compiled or executed locally in this session.