# Retargeting Remediation — Implementation Increment 1

Branch: `feature/retargeting-remediation`
Base: PR #9 head `513213acfb108d84586c4186d08bf538d3e7a04a`
Status: implementation in progress; CI validation pending.

## Scope implemented

### Deterministic canonical bone mapper

Added `CanonicalBoneMapper` as a shared header-only mapping service for BVH and GLB animation import.

Resolution order:
1. Explicit manual override, keyed by normalized source name.
2. Canonical registry exact name.
3. Deterministic alias for Generic, Mixamo, MPFB2/MakeHuman, or CMU source profiles.
4. Unmapped result.

The mapper does not use edit distance, substring matching, side inference, or fuzzy guesses. It reports the mapping kind and normalized source name. A manual override that references an unknown Canonical BoneID is rejected as unmapped.

The initial alias set covers common torso, limb, foot, toe, and MPFB2 finger-chain naming variants. It is still a curated alias table, not a claim of exhaustive support for every vendor rig or every MPFB2 naming revision. It is not a claim of exhaustive support for every vendor rig or every MPFB2 bone. Full 53-joint mapping coverage remains a separate acceptance task.

### Source skeleton metadata

The import-side skeleton profile now records source format, coordinate-system declaration, source joint index, parent index, local/model rest transforms, segment length, deformation/helper role fields with an explicit known/unknown flag, explicit rest-rotation state, and optional inverse-bind-matrix storage. BVH does not provide skin deformation metadata, so its role is left unknown rather than inferred from canonical name mapping. The BVH adapter populates hierarchy-derived model rest transforms and meter-based segment lengths. BVH coordinate convention remains explicitly unspecified rather than guessed. GLB population of this descriptor and inverse-bind matrix decoding remain follow-up work.

### Importer integration

- BVH import options now accept a source rig profile, explicit manual name overrides, per-joint axis corrections, and calibrated local rest rotations.
- BVH joint mapping and GLB animation node mapping use the same mapper.
- Unknown source names remain unmapped; the existing importer diagnostics remain responsible for explaining skipped tracks.

### Translation policies

Runtime translation policies now include:
- `RestPose`: interpret source translation keys relative to source rest-local translation.
- `FirstKey`: interpret keys as displacement from the first sample.
- `RootMotionOnly`: retain translation only on the configured root BoneID, using first-key displacement semantics.
- `Disabled`: omit translation channels while preserving supported rotation/scale channels.

The importer-facing retarget options expose the translation mode and root BoneID instead of hard-coding FirstKey in the adapter. The importer adapter defaults to FirstKey to preserve existing BVH behavior.

### Quaternion key continuity

Retargeted rotation keys are hemisphere-corrected against the preceding output key. This avoids adjacent quaternion samples representing the same orientation with opposite signs, which can cause interpolation to take the long arc.

## Tests added

- Canonical exact mapping.
- CMU alias mapping.
- Explicit manual override.
- Unknown-name rejection without fuzzy guessing.
- BVH importer use of selected CMU mapping profile.
- RootMotionOnly translation filtering.
- Disabled translation filtering.
- Quaternion hemisphere continuity.

## Known limitations / next increment

1. BVH accepts explicit per-joint source-to-canonical axis corrections and calibrated local rest rotations. BVH OFFSET alone cannot determine bone roll/twist, so automatic axis inference is deliberately not claimed.
2. The import layer now preserves a format-independent source hierarchy and optional inverse-bind matrices. The runtime retarget profile remains Canonical-BoneID keyed; inverse-bind matrices are retained as metadata but are not yet used to solve bind-space retargeting.
3. GLB import returns the first skin's source skeleton, including helper ancestors, and now retains those helpers in the AvatarAsset skeleton while preserving the original skin.joints index mapping. Animated non-canonical helper channels are not yet baked.
4. RootMotionOnly extracts translation into a separate cumulative clip track, and AnimationGraphPlayer exposes consume-once displacement. The world/controller layer must apply it; root rotation/yaw extraction is not included.
5. No local build/test was executed by this change authoring environment. GitHub Actions is the authoritative build/test validation for this branch.

## Validation

Pending GitHub Actions on this branch. Do not infer build or test success from source edits alone.


### GLB source skeleton preservation (increment R2)

- `ImportResult::sourceSkeleton` now optionally exposes a format-independent source profile for the first GLB skin.
- The profile retains the complete ancestor chain for every skin joint, including intermediary non-skin helper nodes, in parent-before-child order.
- Node rest transforms are decoded from glTF TRS or decomposed from column-major node matrices. The profile records local/model rest transforms, source node indices, canonical mapping, helper/deforming role, and segment lengths in meters.
- FLOAT MAT4 `inverseBindMatrices` accessors are decoded in glTF skin-joint order and attached to the corresponding source joints. Invalid hierarchy, transforms, or inverse-bind accessors produce diagnostics rather than fabricated metadata.
- The `AvatarAsset` skeleton now also retains the complete ancestor chain, including intermediary helper nodes. Skin `JOINTS_0` indices continue to address the original `skin.joints` ordering through an explicit node-to-asset-joint map.
- Import-side retargeting folds static non-canonical helper ancestors into canonical rest transforms and corresponding animation keys before passing the clip to the runtime retargeter. Animated helper-node channels are still not baked; the GLB decoder reports/omits non-canonical channels as before.
- Tests now cover a helper between Spine and Head, accumulated model-space rest translation, and inverse-bind matrix preservation.

### Coordinate-frame boundary

The source descriptor explicitly labels glTF as glTF coordinates and does not silently claim that glTF and UVW axes are identical. This increment preserves source-space values and requires an explicit `sourceToTargetCoordinateRotation` when the source and target bases differ. Per-bone corrections are derived from full model-space rest orientations; automatic coordinate-system inference is not claimed.


### Parent/rest-frame axis conversion

- Import-side retargeting now derives a per-bone local-delta correction from the complete source and target model-space rest orientations:
  `C_i = inverse(R_target_model_rest(i)) * Q_source_to_target * R_source_model_rest(i)`.
- The runtime retargeter's existing conjugation `C_i * delta_source * inverse(C_i)` therefore accounts for different parent orientations and static helper ancestors folded into the canonical source bone.
- Explicit caller-provided BVH axis corrections take precedence and are marked as explicit in the source profile.
- `AnimationRetargetOptions::sourceToTargetCoordinateRotation` makes the global source-to-target basis conversion explicit. Its identity default is only correct when the caller has established that both declared coordinate bases are aligned; this code does not silently infer an axis conversion from BVH offsets.
- Regression coverage checks a source helper/rest frame rotated relative to a target bind frame and verifies the resulting global motion orientation.


### Root-motion extraction and one-shot consumption

- `AnimationClip` now has an independent cumulative `rootMotionTranslations` track. It is validated alongside bone tracks and sampled in unwrapped time; looping playback accumulates each clip's cycle displacement, including negative playback time.
- `RootMotionOnly` retargeting moves the configured root bone's translation keys out of its pose track, converts the displacement into target model-space using the target root rest orientation, and leaves no duplicate root translation to be applied by skeletal pose evaluation.
- `AnimationGraph` evaluates root displacement through Clip, Blend, and Output nodes, so graph blends produce a blended root trajectory.
- `AnimationGraphPlayer` accumulates displacement between updates and exposes `consumeRootMotionDelta`. Each accumulated delta can be consumed once; subsequent calls return false until another update produces motion. Multiple unconsumed updates accumulate safely.
- The world/controller layer remains the owner of applying this displacement to the Avatar's world transform. The Avatar pose player does not move the entity itself, preventing double application.
- Root rotation extraction and yaw-only filtering are not included yet; this increment handles translation-only root motion.
