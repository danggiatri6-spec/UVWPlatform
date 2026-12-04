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

GitHub Actions run `47377211316` (commit `34b3b72ce5db97cf80474e293604101d617fb761`, PR #9) completed the Ubuntu workspace build and tests successfully: configure passed, full build passed, and all 5 CTest targets passed, including `uvw_avatar_import_tests`. The Windows job in this run was still configuring when this report was updated. On the immediately preceding implementation commit `f6e92fd85f1e19d81855e11fa12a106d3c814e2f`, Windows and Ubuntu both built successfully and all 5 CTest targets passed on each platform; the latest fixture-only expansion (multiple clips and STEP diagnostics) is being revalidated on Windows.

## Known limitations

- STEP and CUBICSPLINE interpolation are diagnosed and skipped.
- Sparse accessors are diagnosed and skipped.
- External URI buffers are not supported in this increment.
- Morph-weight animation is diagnosed and deferred.
- Exact canonical node names are required; retargeting and fuzzy matching are intentionally excluded.
- The current synthetic regression fixture covers two valid clips (Head and Hips), LINEAR translation/rotation/scale channels, glTF-to-GLM quaternion ordering, explicit STEP interpolation diagnostics, and imported-clip playback through AnimationGraphPlayer into AvatarInstance. A broader malformed-accessor matrix and real-asset validation remain to be added.
- Imported clip playback through AnimationGraphPlayer has not yet been demonstrated end-to-end.
- No real external GLB/VRM asset has been used, and no Overte scene playback claim is made.

## Next work

1. Confirm Linux and Windows workspace CI.
2. Add rotation, scale, multiple clips/bones, and malformed accessor tests.
3. Add an imported clip -> AnimationGraphPlayer -> AvatarInstance pose assertion.
4. Validate against a redistributable GLB/VRM animation fixture if licensing permits.
