# P1 — GLB/glTF Animation Import

Status: implementation in progress; initial LINEAR bone-channel decoder and synthetic GLB coverage committed  
Branch: `feature/gltf-animation-import`  
Base: `feature/avatar-animation-runtime-unification` at `1cb7f17a748d8ce1e7b5a5a6d332100f2ef5c93b`

## Goal

Extend the existing GLB/glTF import path so animation data is imported into the canonical UVW runtime animation contract. Imported clips must be usable by `AnimationGraphPlayer` without introducing a second pose or math representation.

## Verified source state

- `GlbImporter` currently parses GLB v2 JSON/BIN chunks, materials, the first skin, nodes/joints, mesh geometry, and basic skinning.
- Its accessor helper is private to `GlbImporter.cpp` and currently supports bufferView-backed accessors in the GLB BIN chunk.
- The importer currently does not read the top-level glTF `animations` array.
- `ImportResult` currently contains only success, AvatarAsset, and diagnostics; it has no animation clip collection.
- Production clip types already exist in `uvw::runtime::avatar::AnimationClip` and `BoneTrack`, keyed by stable `uvw::avatar::BoneID`.
- Runtime clip validation is provided by `validateAnimationClip`; graph playback maps BoneID to the target asset's `CanonicalRigBinding`.

## Contract decisions

1. Animation clips are import results, not mutable fields on `AvatarAsset`. AvatarAsset remains immutable model/rig/mesh data; clips remain separately selectable runtime data.
2. The import result will expose canonical `AnimationClip` values (or immutable shared values if ownership requires it). No custom Vec3/Quat/Transform types may be introduced.
3. Each glTF animation becomes one UVW clip. Each channel is mapped from target node -> canonical BoneID. Multiple channels targeting the same bone are merged into one BoneTrack.
4. The initial supported interpolation is LINEAR. STEP and CUBICSPLINE must be explicitly diagnosed as unsupported; they must never be silently interpreted as LINEAR.
5. Initial channel paths are translation, rotation, and scale. Morph-weight animation is deferred and must be reported, not silently imported as bone animation.
6. Initial binary scope is glTF 2.0 GLB with animation accessor data in the embedded BIN chunk. External URI buffers are outside this increment.
7. Input timestamps are seconds, as specified by glTF. Duration is the maximum imported input timestamp.
8. Rotation output is glTF XYZW and must be converted to GLM quaternion constructor order WXYZ, checked for finite/non-zero length, then normalized.
9. Unknown/non-canonical node names are skipped with diagnostics. No guessed retargeting or name fuzzy matching in this increment.
10. Sparse accessors, non-FLOAT animation accessors, malformed strides, invalid indices, and mismatched input/output counts must fail the affected clip/channel safely with diagnostics.

## Current implementation state (2026-12-04)\n\nImplemented on this branch:\n\n- `ImportResult` now exposes `std::vector<uvw::runtime::avatar::AnimationClip> animations`; clips remain separate from immutable `AvatarAsset`.\n- `avatar_import` links to `avatar_runtime` and builds the internal `GlbAnimationDecoder`.\n- `GlbImporter::importFromBytes` invokes animation decoding after the static asset has been built successfully.\n- Decoder reads embedded GLB BIN animation accessors for FLOAT SCALAR timestamps and FLOAT VEC3/VEC4 outputs; validates view bounds, accessor bounds, stride/alignment, count, and finite values.\n- LINEAR translation, rotation, and scale channels are mapped by exact case-insensitive canonical node name to `BoneID`; channels for a bone are combined into one `BoneTrack`.\n- glTF XYZW quaternions are converted to GLM WXYZ and normalized after zero/non-finite checks.\n- Unsupported interpolation, morph weights, non-canonical targets, sparse accessors, malformed accessors, and bad timestamps are diagnosed; unsupported channels are skipped.\n- Synthetic GLB fixture now includes a Head translation animation and asserts canonical clip content.\n- Avatar workspace CI was enabled for this feature branch; run status must be checked before claiming build/test success.\n\nNot yet implemented or verified:\n\n- STEP and CUBICSPLINE playback.\n- Sparse accessor decoding.\n- External URI buffers.\n- Morph-weight animation.\n- Multiple-animation / multi-bone / rotation / scale / malformed-data fixture matrix.\n- Real redistributable GLB/glTF fixture validation.\n- Imported-clip AnimationGraphPlayer end-to-end numerical playback test.\n\n## Implementation sequence

### A. Import result and dependency boundary
- Add a clip collection to ImportResult using the production runtime AnimationClip type.
- Make avatar_import link against avatar_runtime (runtime already depends on avatar_asset; this direction is acyclic).
- Keep AvatarAsset free of animation playback state.

### B. Animation accessor decoding
- Reuse or extract checked accessor decoding for FLOAT SCALAR time inputs and FLOAT VEC3/VEC4 outputs.
- Check bufferView and accessor offsets, byteStride, counts, componentType, type, and BIN bounds using overflow-safe arithmetic.
- Reject unsupported sparse accessors until a complete sparse decoder is implemented.

### C. glTF animation decoding
- Parse animations[].samplers and animations[].channels.
- Resolve sampler input/output accessors.
- Resolve target node names through the exact canonical bone registry mapping used by the imported skeleton.
- Merge translation/rotation/scale channels by BoneID.
- Enforce LINEAR interpolation and reject unsupported interpolation with a diagnostic.
- Validate every completed clip using validateAnimationClip before exposing it.

### D. Tests
Synthetic GLB fixtures must cover:
- translation and rotation channels on one bone;
- scale channel;
- multiple bones and multiple clips;
- non-identity joint ordering;
- unsorted or duplicate timestamps;
- unsupported STEP and CUBICSPLINE interpolation;
- malformed accessor index, bounds, stride, component type, and count mismatch;
- non-canonical target node;
- invalid zero quaternion;
- graph playback of an imported clip into an AvatarInstance.

### E. End-to-end validation
- Import a real redistributable GLB/glTF animation fixture if licensing permits.
- Run AnimationGraphPlayer against the imported clip and confirm the expected local pose numerically.
- Keep actual Overte visual playback validation separate; that is owned by the parallel Overte integration task.

## Non-goals

- No changes to Overte host integration.
- No new animation graph node types.
- No retargeting, root motion, IK, events, morph-weight animation, or CUBICSPLINE support in this increment.
- No changes to main or merging PR #4.

## Acceptance

- ImportResult exposes validated canonical animation clips.
- Existing static GLB/glTF import behavior remains unchanged when no animations are present.
- Unsupported/malformed animation data is diagnosed clearly and does not corrupt the AvatarAsset.
- Windows and Ubuntu Avatar workspace CI passes.
- Docs record actual test outcomes; no real-asset or live-scene claim without evidence.


## Scope revision — 2026-12-05: BVH is a first-class animation input

The project decision is that BVH support is required independently of any VRM/VRMA support. VRM-specific Avatar formats and modules are out of scope. The animation import boundary is expected to accept independent motion formats and produce UVW AnimationClip values.

A first BVH text importer is being added in this branch:
- Parses BVH HIERARCHY, ROOT/JOINT nesting, OFFSET, CHANNELS, End Site, MOTION, frame count, frame time, and frame samples.
- Converts position channels to meters using an explicit BvhImportOptions::translationScaleToMeters (default 0.01, conventional centimeter assumption; callers must override when source units differ).
- Converts ordered Euler rotation channels to normalized quaternions.
- Maps canonical names and a deliberately small set of common BVH/Mixamo aliases to stable BoneIDs.
- Emits diagnostics for unmapped and duplicate canonical joints; rejects malformed hierarchy, unsupported channels, truncated frames, invalid frame timing, and excessive input sizes.
- Does not yet perform rest-pose correction, axis-profile conversion, skeleton-length retargeting, twist distribution, or root-motion policy. This is an import/decode step, not complete cross-skeleton retargeting.

BVH importer acceptance is separate from GLB acceptance: synthetic tests cover channel order, unit scaling, aliases, malformed/truncated files, and unmapped-joint diagnostics. Real motion-capture corpus validation and retarget quality remain follow-up work.


## BVH source-rig preservation update

The BVH result now retains source skeleton metadata alongside the canonical clip: original joint names, parent indices, source OFFSET values converted to meters, declared channel names, canonical BoneID matches, frame count, and frame time. This is intentionally separate from AvatarAsset and preserves the information needed to build source SkeletonProfiles and a future retargeting pass. OFFSET is preserved but is not yet used for rest-pose correction.
