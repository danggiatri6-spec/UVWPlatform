# MPFB2 body, skin, morph and clothing module — one-shot acceptance

Antigravity is the local acceptance operator only. Do not modify source during
this run; report failures with exact commands, logs and artifacts.

## 1. Sync

Use feature/mpfb2-glb-morph-import. Confirm the worktree is clean and checked
out at the remote branch HEAD. Do not merge to main, rebase shared work or
force-push.

## 2. Automated tests

Run the focused Python suites and the existing validator suite:

    python tools/test_uvw_glb_metadata.py
    python tools/test_mpfb2_body_bundle.py
    python tools/test_validator.py

Build the complete C++ workspace in Debug and Release, then run full CTest in
each configuration:

    cmake --build <debug-build-dir> --config Debug
    ctest --test-dir <debug-build-dir> -C Debug --output-on-failure
    cmake --build <release-build-dir> --config Release
    ctest --test-dir <release-build-dir> -C Release --output-on-failure

Do not stop after the first passing subproject. Include import, asset, runtime
and Windows Viewer targets.

## 3. Real Blender exports

Use the authoritative MPFB2 female and male .blend files. Inspect each original
body mesh and record its actual raw source vertex count. Never copy a count
between genders or infer it from the modifier-evaluated mesh.

For each gender, confirm:
- HeadMat and BodyMat material roles exist.
- The body has its expected Armature modifier and deforming bone groups.
- Shape Keys exist and have stable uvw_morph_id properties.
- Shared creator sliders have matching IDs and identical name/category/
  default/min/max/expressionTags on both genders.
- HeadMat and BodyMat UVs are authored for separate skin images.
- MASK is intentionally applied while the Armature remains exported as a skin.

Export each gender using the actual MHCLO basemesh token, version and raw count:

    blender --background <female.blend> --python tools/export_mpfb2_glb.py -- --output <release/female/body.glb> --topology-id <basemesh-token> --topology-version <female-version> --source-vertex-count <female-raw-count>
    blender --background <male.blend> --python tools/export_mpfb2_glb.py -- --output <release/male/body.glb> --topology-id <basemesh-token> --topology-version <male-version> --source-vertex-count <male-raw-count>

Verify source topology attributes/metadata, glTF skin, JOINTS_0/WEIGHTS_0,
inverse bind matrices, morph targets and semantic metadata. Confirm FLOAT
source IDs were converted to UINT32 without changing IDs. Confirm the expected
HeadMat/BodyMat material partition and UV channels are present.

The topology ID must exactly match the MHCLO basemesh token. The version
distinguishes the exact exported source revision.

## 4. Build a multi-skin body bundle

Create body_bundle_input.json in the release directory. Example:

    {
      "format": "uvw-mpfb2-body-bundle-input-v1",
      "variants": [
        {
          "id": "female",
          "glb": "female/body.glb",
          "skins": [
            {"id":"base","display_name":"Base","head_skin":"female/skins/base/head.png","body_skin":"female/skins/base/body.png"},
            {"id":"warm","display_name":"Warm","head_skin":"female/skins/warm/head.png","body_skin":"female/skins/warm/body.png"}
          ]
        },
        {
          "id": "male",
          "glb": "male/body.glb",
          "skins": [
            {"id":"base","display_name":"Base","head_skin":"male/skins/base/head.png","body_skin":"male/skins/base/body.png"}
          ]
        }
      ]
    }

Use unique lowercase skin IDs. Every HeadSkin and BodySkin image must be PNG
or JPEG and no larger than 2048 pixels on either axis. Keep all resources inside
the release directory.

The input manifest is parsed as strict JSON: duplicate object keys and
non-standard numeric constants such as NaN/Infinity are rejected rather than
silently accepted with implementation-dependent values.

Run:

    python tools/build_mpfb2_body_bundle.py --input <release/body_bundle_input.json>

Inspect uvw_mpfb2_body_bundle.json and every content-addressed
uvw_skin_<gender>_<skin-id>_<hash>.json package. Verify:
- Female and male share at least one stable semantic morph ID.
- Shared morphs have identical name, category, default/min/max and expression tags.
- Every skin package binds its own HeadSkin and BodySkin images to the correct
  source topology ID/version.
- Each material role has the requested TEXCOORD channel with POSITION-matched
  count; inspect recorded UV min/max/span.
- All images are hashed and within the 2048-pixel limit.
- Manifest package paths match files actually written.

The bundle tool reports UV bounds but does not repack UVs or remap atlas
subregions. HeadMat and BodyMat UVs must already be authored for their separate
skin images.

## 5. Viewer integration

For each gender, launch the Windows V0 Viewer with its GLB and one generated
SkinPackage sidecar:

    uvw_v0_viewer.exe --glb <release/female/body.glb> --skin-package <release/uvw_skin_female_base_<hash>.json> --capture-dir <capture/female>
    uvw_v0_viewer.exe --glb <release/male/body.glb> --skin-package <release/uvw_skin_male_base_<hash>.json> --capture-dir <capture/male>

Then load one or more real MHCLO garments. Repeat --mhclo for each layer; repeat --clothing-item-id once per garment if explicit IDs are needed. Rig type and body mesh index are shared by all garments in this Viewer invocation:

    uvw_v0_viewer.exe --glb <release/female/body.glb> --skin-package <release/uvw_skin_female_base_<hash>.json> --mhclo <clothing/shirt.mhclo> --mhclo <clothing/pants.mhclo> --rig-type <rig-type> --body-mesh-index <body-mesh-index> --clothing-item-id shirt --clothing-item-id pants --capture-dir <capture/female-clothed>

Verify in the actual Viewer:
- HeadSkin and BodySkin decode and render on their intended material zones.
- A different SkinPackage changes the intended skin images.
- Shared body/face Morph IDs produce one slider state and deform all matching
  mesh partitions consistently.
- Body morph changes refit clothing to the deformed body surface.
- MHW sidecar layers preserve replacement order; final garment weights satisfy
  the normalized algebraic-sum invariant.
- MHCLO delete_verts hides the intended body faces.
- Clothing and body deform together under representative poses.
- No obvious UV mismatch, severe clipping or new seam discontinuity appears.

Capture screenshots and keep Viewer run logs. Record the exact GLB,
SkinPackage, MHCLO, rig type, body mesh index and Blender versions.

## 6. Existing-GLB MHCLO clothing source correspondence

This path is for a Blender scene that exports the body and garment meshes into
one GLB, then binds each MHCLO sidecar to an already-imported clothing mesh.
It is distinct from importing a companion OBJ as additional render geometry.

Before authoring IDs, record the exact source files and coordinate spaces:
- Body source OBJ: the authoritative, unsplit MakeHuman/MPFB2 body vertex
  namespace referenced by the MHCLO `basemesh` token.
- Garment source OBJ: the exact companion OBJ whose raw `v` record order
  corresponds to that garment's MHCLO fit records.
- Blender target: each final mesh object's mesh-local coordinates after the
  approved topology-preserving operations.
- Source vertex counts: count raw OBJ `v` records independently for the body
  and every garment. Do not substitute evaluated/render vertex counts.

Author the body map separately on every exported body partition (for example,
HeadMat and BodyMat) using the same body OBJ, topology ID, version and raw
source count. Author each garment with its own companion OBJ and its own
garment topology ID/version/count. Example command shape:

    blender --background <authoring-scene.blend> --python tools/author_mpfb2_source_ids.py -- --object <BodyMatObject> --source-obj <authoritative-body.obj> --topology-id <mhclo-basemesh-token> --topology-version <body-source-version>
    blender --background <authoring-scene.blend> --python tools/author_mpfb2_source_ids.py -- --object <ClothingObject> --source-obj <garment-companion.obj> --topology-id <garment-topology-id> --topology-version <garment-source-version>

Run the body command for every body mesh partition that participates in
MHCLO body fitting. Run the garment command for every garment mesh. Repeat
with the corresponding object/source pair; never copy one object's ID array
onto another object. If OBJ coordinates are not already in the target object's
mesh-local space, supply `--source-to-mesh` with the measured, row-major affine
4x4 transform. Do not infer an axis swap, unit scale or origin offset from
appearance, and do not loosen the matching tolerance to force a match.

After authoring, export all intended mesh objects together with
`tools/export_mpfb2_glb.py`. Every selected object must carry a complete
source-ID attribute and topology property triplet when multiple objects are
selected. Confirm the resulting GLB has independent mesh/primitive metadata
and source-ID accessors for each topology domain. HeadMat/BodyMat share the
body domain; garments retain their own domain.

For each MHCLO sidecar, bind the already-exported clothing mesh using the
matching mesh index. Pair repeated `--mhclo` and `--clothing-mesh-index`
arguments in the same garment order, and use the actual body mesh index:

    uvw_v0_viewer.exe --glb <release/female/body-and-clothing.glb> --mhclo <clothing/shirt.mhclo> --clothing-mesh-index <shirt-mesh-index> --body-mesh-index <body-mesh-index> --rig-type <rig-type> --capture-dir <capture/female-clothed>

Before accepting the run, verify:
- The body's source topology ID exactly equals the MHCLO `basemesh` token.
- Body source count equals the authoritative body OBJ raw vertex count.
- Each garment's source count equals its companion OBJ raw vertex count and
  the MHCLO fit-record count for that garment.
- Every imported render vertex has exactly one source-ID entry; seam-split
  render vertices may intentionally share a source ID.
- Body and garment source IDs are within their own declared topology domains.
- No body or garment mapping was accepted merely because counts, names or
  vertex positions looked similar.

Do not use historical mesh indices as permanent identifiers. Re-read the
current import log and confirm mesh names, material assignments and indices
for every GLB revision before launching the Viewer.

### BodySkin override versus clothing appearance

The runtime applies a SkinPackage zone to one material index selected by its
`MaterialSemanticRole`; the preview renderer looks up that override using
each submesh's own `materialIndex`. Therefore, when a dress appears to change
with BodySkin, record the actual material index and semantic role used by every
dress submesh before calling it a renderer texture-state leak.

Capture a table with mesh name, submesh range, material index, material name
and semantic role for the body and garment meshes. If a dress submesh uses the
same material index as BodyMat, fix the GLB material assignment/partition.
If it uses a different material index, inspect whether the apparent skin color
is actually the body surface visible through garment gaps or failed Body Mask
triangles; compare garment-only, body-only and combined captures. Do not change
the SkinPackage override scope to all materials as a workaround.

## 7. Automated existing-GLB clothing correspondence audit

After the GLB and MHCLO sidecars are exported, run the audit against the exact
authoritative body OBJ and garment companion OBJ used for source-ID authoring:

    python tools/audit_mpfb2_clothing_binding.py --glb <release/female/body-and-clothing.glb> --body-mesh-index <viewer-body-mesh-index> --clothing-mesh-index <viewer-clothing-mesh-index> --body-source-obj <source/female-body.obj> --garment-source-obj <source/shirt.obj> --mhclo <clothing/shirt.mhclo> --report <release/audits/shirt.json>

The Viewer mesh indices are UVW imported mesh indices: the importer emits one
runtime MeshData for each importable glTF primitive. The audit maps these
indices back to glTF mesh/primitive indices and records material assignments.
Do not assume glTF mesh index and Viewer mesh index are identical when a mesh
contains multiple primitives or preceding primitives are skipped.

The audit checks:
- Body topology ID equals the MHCLO `basemesh` token.
- Body and garment source counts equal their respective raw OBJ `v` record counts.
- MHCLO fit-record count equals the garment raw OBJ vertex count.
- Selected body and garment primitives contain complete in-range source-ID
  accessors and have per-mesh/per-primitive metadata.
- Selected GLB mesh nodes retain a glTF skin.
- MHCLO body references and delete_verts stay inside the body source domain.
- Every MHCLO body reference is actually represented by the selected Viewer body
  primitive's `_UVW_SOURCE_VERTEX_ID` map; weighted three-vertex fits must match
  exactly one non-ambiguous triangle in that primitive's imported index buffer.
  MHCLO `delete_verts` ranges must also stay at or below the maximum source ID
  represented by that selected body mesh, matching runtime validation. Body
  seam-split render vertices that share a source ID must retain identical
  positions, as required by the runtime MHCLO resolver.
- The Viewer-index flattening skips primitives whose POSITION accessor cannot
  be imported, matching the GLB importer's one-MeshData-per-importable-primitive
  counter. The selected body/clothing source mesh must each have exactly one
  node instance and that node must retain a glTF skin.
- Material indices/names are recorded for the selected body and clothing meshes.
  A GLB with no material array and no primitive material uses the importer's
  synthetic `DefaultGlbMaterial` in the audit report.

The MHCLO parser checks the same relevant row shape as the runtime importer:
single-index fit rows, nine-field weighted rows, finite barycentric weights
summing to one, finite offsets, and strict `delete_verts` range/list syntax.
The integer after `verts` is a reserved starting-index field: MPFB2 parses it
but currently ignores its value and always numbers fit rows from zero. It is
not a declared fit-record count; the audit checks the actual number of parsed
fit rows against the companion garment OBJ raw vertex count.

Section handling follows MPFB2's parser: blank lines close the active section;
standalone `#` comment lines and `material`/`vertexboneweights...` metadata
are skipped without closing it; the first other non-numeric line terminates
and is discarded. Therefore `name` metadata inside a `verts` block terminates
that block, and a `delete_verts` declaration immediately after the final fit
row must be separated by a blank line. Inline comment tokens are not stripped
from numeric rows and are validated as ordinary tokens.

Run the focused tests:

    python tools/test_audit_mpfb2_clothing_binding.py

A PASS is a structural/count-alignment result only. It cannot prove that the
Blender source-to-mesh transform was correct or that every authored source ID
points to the intended OBJ position. It also cannot establish visual clothing
fit, Body Mask behavior, skin appearance or renderer correctness. Those still
require actual Blender logs and Viewer captures.

## 8. Acceptance report



Return one report with:
- Exact branch HEAD and clean/dirty worktree state.
- Debug/Release build and full CTest summaries.
- All Python test summaries.
- Female/male source counts, topology IDs and versions.
- Blender/exporter versions and export logs.
- Bundle manifest and package filenames.
- HeadMat/BodyMat UV bounds.
- Viewer screenshots, logs and visual results.
- Every failure marked BLOCKED/FAILED with reproduction steps.

Do not claim visual acceptance without an actual Viewer screenshot and run log.
