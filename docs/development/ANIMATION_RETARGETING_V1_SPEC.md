# Animation Retargeting v1

## Goal

Transfer animation clips from a source skeleton profile to a target AvatarAsset without requiring equal joint indices or identical bind orientations. The first implementation is format-independent: BVH, GLB, and future importers can construct the same SkeletonProfile.

## Data contract

Each source profile joint stores its name, parent index, optional canonical BoneID, local rest transform, and an explicit source-local-to-UVW-local axis correction quaternion. Parent joints must precede children. Duplicate canonical IDs are rejected rather than guessed or merged.

The target is an AvatarAsset; its CanonicalRigBinding resolves semantic BoneID values to target joint indices, and its BindPose supplies target local bind transforms.

## v1 transfer rules

1. Only explicit canonical BoneID matches are transferred. There is no fuzzy name matching.
2. Rotation keys are converted to source rest-relative deltas, axis-corrected, then composed onto the target bind rotation.
3. Translation keys preserve motion relative to the first source key and apply the configured scalar and axis correction on top of target bind translation.
4. Scale transfer is opt-in. When enabled, source scale ratios relative to the first key are applied to target bind scale.
5. Tracks without a source profile mapping or target rig binding are skipped with a warning. A clip with no surviving tracks fails.
6. Output is validated by the runtime validateAnimationClip contract before success is reported.

## Deliberate v1 limitations

- The BVH importer currently records offsets but not a measured source rest orientation; BVH source profiles therefore begin with identity rest rotations unless a later calibration step supplies them.
- Axis correction is explicit input, not inferred from file names or joint geometry.
- Translation scaling defaults to 1.0. Automatic body-height/limb-length scaling is not yet implemented.
- No twist-bone distribution, IK reconstruction, missing-bone synthesis, finger-chain remapping, or 1:N/N:1 retarget mapping.
- This implementation does not claim visually correct retargeting across arbitrary rigs. Real avatar fixture validation remains required.
