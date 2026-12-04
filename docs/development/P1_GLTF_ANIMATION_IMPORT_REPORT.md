# P1 GLB/VRM Animation Import — Implementation Report

Date: 2026-12-04  
Branch: `feature/gltf-animation-import`  
Base: `feature/avatar-animation-runtime-unification`

## Delivered in this increment

- Added canonical animation clips to `ImportResult` using the production `uvw::runtime::avatar::AnimationClip` type. Animation data remains outside `AvatarAsset`.
- Linked `uvw_avatar_import` against `uvw::avatar_runtime`.
- Added an internal GLB animation decoder and connected it to the successful `GlbVrmImporter::importFromBytes` path.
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
- `source/avatar_import/src/GlbVrmImporter.cpp`
- `source/avatar_import/src/GlbAnimationDecoder.hpp`
- `source/avatar_import/src/GlbAnimationDecoder.cpp`
- `source/avatar_import/tests/AvatarImportTests.cpp`
- `.github/workflows/avatar-workspace-ci.yml`
- `docs/development/P1_GLTF_ANIMATION_IMPORT_PLAN.md`

## Test status

A GitHub Actions Avatar Workspace CI run was triggered for this branch. Its result is pending at the time this report was written; no build or test success is claimed until the run completes.

## Known limitations

- STEP and CUBICSPLINE interpolation are diagnosed and skipped.
- Sparse accessors are diagnosed and skipped.
- External URI buffers are not supported in this increment.
- Morph-weight animation is diagnosed and deferred.
- Exact canonical node names are required; retargeting and fuzzy matching are intentionally excluded.
- The current regression fixture covers one LINEAR translation channel. Rotation, scale, multiple clips/bones, malformed-data matrix, and real-asset validation remain to be added.
- Imported clip playback through AnimationGraphPlayer has not yet been demonstrated end-to-end.
- No real external GLB/VRM asset has been used, and no Overte scene playback claim is made.

## Next work

1. Confirm Linux and Windows workspace CI.
2. Add rotation, scale, multiple clips/bones, and malformed accessor tests.
3. Add an imported clip -> AnimationGraphPlayer -> AvatarInstance pose assertion.
4. Validate against a redistributable GLB/VRM animation fixture if licensing permits.
