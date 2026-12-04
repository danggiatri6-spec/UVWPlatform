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

1. BVH now accepts explicit per-joint source-to-canonical axis correction quaternions and calibrated local rest rotations. BVH OFFSET alone cannot determine bone roll/twist, so automatic axis inference is deliberately not claimed.
2. The current runtime profile is still keyed by Canonical BoneID and does not yet preserve the complete source joint hierarchy, source bind matrices, or inverse-bind matrices. A follow-up must add a format-independent source skeleton descriptor and distinguish Rest Pose from Skin Bind Pose.
3. GLB alias mapping improves node-name recognition, but the GLB importer still does not return a complete source skeleton profile to callers. Imported clips still use canonical BoneID tracks.
4. RootMotionOnly currently filters the animation clip to root translation keys; it does not create a separate extracted root-motion trajectory or apply it to world/entity movement. Runtime ownership and consume-once semantics remain to be designed.
5. No local build/test was executed by this change authoring environment. GitHub Actions is the authoritative build/test validation for this branch.

## Validation

Pending GitHub Actions on this branch. Do not infer build or test success from source edits alone.
