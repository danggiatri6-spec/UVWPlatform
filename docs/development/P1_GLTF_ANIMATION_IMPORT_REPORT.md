# P1 GLB/glTF Animation Import — Implementation Report

Date: 2026-12-04  
Branch: `feature/gltf-animation-import`  
Base: `feature/avatar-animation-runtime-unification`

## Delivered in this increment

- Added canonical animation clips to `ImportResult` using the production `uvw::runtime::avatar::AnimationClip` type. Animation data remains outside `AvatarAsset`.
- Linked `uvw_avatar_import` against `uvw::avatar_runtime`.
- Added an internal GLB animation decoder and connected it to the successful `GlbImporter::importFromBytes` path.
- Supports embedded GLB BIN FLOAT accessors for:
  - SCALAR input timestamps
  - VEC3 translation
  - VEC3 scale
  - VEC4 rotation
- Supports LINEAR interpolation only.
- Maps node names to canonical BoneIDs by exact case-insensitive match against the canonical bone registry.
- Merges channels targeting the same canonical bone into one BoneTrack.
- Converts glTF quaternion XYZW to GLM constructor WXYZ, rejects non-finite and zero-length values, and normalizes accepted quaternions.
- Checks accessor indices, component types, accessor types, bufferView bounds, stride/alignment, count agreement, timestamp ordering, and finite output values.
- Reports unsupported interpolation, morph weights, sparse accessors, non-canonical target nodes, and malformed channel data through import diagnostics.
- Added a synthetic GLB regression fixture containing a Head translation clip and assertions for clip name, duration, BoneID, key count, value, and runtime clip validation.

## Files changed

- `source/avatar_import/include/uvw/import/ImportDiagnostics.hpp`
- `source/avatar_import/CMakeLists.txt`
- `source/avatar_import/src/GlbImporter.cpp`
- `source/avatar_import/src/GlbAnimationDecoder.hpp`
- `source/avatar_import/src/GlbAnimationDecoder.cpp`
- `source/avatar_import/tests/AvatarImportTests.cpp`
- `.github/workflows/avatar-workspace-ci.yml`
- `docs/development/P1_GLTF_ANIMATION_IMPORT_PLAN.md`

## Test status

GitHub Actions run `47377211316` (commit `34b3b72ce5db97cf80474e293604101d617fb761`, PR #9) completed successfully on both Ubuntu and Windows. Both platforms configured and built the complete Avatar workspace, then passed all 5 CTest targets, including `uvw_avatar_import_tests`. The tested commit includes the expanded synthetic fixture with two valid clips, LINEAR translation/rotation/scale, STEP diagnostics, and AnimationGraphPlayer-to-AvatarInstance pose application. Subsequent commits on this branch only updated documentation and public API comments.

## Known limitations

- STEP and CUBICSPLINE interpolation are diagnosed and skipped.
- Sparse accessors are diagnosed and skipped.
- External URI buffers are not supported in this increment.
- Morph-weight animation is diagnosed and deferred.
- Exact canonical node names are required; retargeting and fuzzy matching are intentionally excluded.
- The current synthetic regression fixture covers two valid clips (Head and Hips), LINEAR translation/rotation/scale channels, glTF-to-GLM quaternion ordering, explicit STEP interpolation diagnostics, and imported-clip playback through AnimationGraphPlayer into AvatarInstance. A broader malformed-accessor matrix and real-asset validation remain to be added.
- Imported clip playback through AnimationGraphPlayer has not yet been demonstrated end-to-end.
- No real external GLB/glTF asset has been used, and no Overte scene playback claim is made.

## Next work

1. Confirm Linux and Windows workspace CI.
2. Add rotation, scale, multiple clips/bones, and malformed accessor tests.
3. Add an imported clip -> AnimationGraphPlayer -> AvatarInstance pose assertion.
4. Validate against a redistributable GLB/glTF animation fixture if licensing permits.


## Scope revision — 2026-12-05

- VRM-specific importer classes, source-format values, extension detection, mock importer, and tests were removed. Standard glTF 2.0 / GLB remains supported.
- The Avatar Inspector no longer exposes a VRM mock mode; its default mock mode is glTF.
- A standalone BVH animation importer is being added, returning canonical UVW AnimationClip values without requiring an AvatarAsset.
- BVH import currently maps canonical joint names plus a limited alias set and decodes ordered Euler channels. It assumes centimeter source translations by default (configurable) and does not yet perform rest-pose/axis/limb-length retargeting.
- CI run 47381154826 failed on both platforms because Avatar Inspector still referenced the removed MockVrmImporter. The stale reference has been corrected in the next working commit; the new BVH code has not yet been validated by CI.


## BVH source-rig preservation

The BVH result also carries the parsed source hierarchy (joint names, parent indices, meter-scaled OFFSET values, declared channels, and canonical BoneID matches) plus frame count and frame time. This prevents the importer from discarding the source rig metadata needed by the planned Skeleton Profile / Retargeting layer. This metadata preservation is not itself retargeting.
