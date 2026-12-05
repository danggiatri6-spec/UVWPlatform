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

## 6. Acceptance report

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
