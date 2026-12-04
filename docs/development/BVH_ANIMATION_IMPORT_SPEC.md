# BVH Animation Import — Initial Contract

Status: initial implementation in progress  
Owner: UVW Avatar Import  
Target: canonical AnimationClip values consumed by the existing Animation Runtime

## Purpose

BVH is a required external motion interchange format for UVW. The importer decodes BVH hierarchy/channel data into UVW runtime animation clips. It does not make BVH a runtime representation and does not require a BVH skeleton to become an AvatarAsset.

## Input and output

- Input: BVH text containing HIERARCHY, one ROOT, nested JOINT blocks, OFFSET, CHANNELS, optional End Site, and MOTION frame data.
- Output: one canonical UVW AnimationClip in a BvhAnimationImportResult.
- Animation tracks are keyed by stable BoneID, never by imported joint array index.
- The result preserves source skeleton metadata for every ROOT/JOINT: original name, parent index, OFFSET converted to meters, declared channel names, and the canonical BoneID match (or invalid ID when unmapped).
- The result also records frame count and frame time. This metadata is retained for the future Skeleton Profile / Retargeting system.
- Unknown helper joints are parsed so their frame values remain correctly aligned, then skipped with a warning if they do not map to a canonical bone.
- Duplicate source joints mapping to the same canonical BoneID are diagnosed; only the first mapping contributes a track.

## Initial supported channel set

- Xposition, Yposition, Zposition
- Xrotation, Yrotation, Zrotation
- Rotation channels are composed in the order declared by the BVH joint's CHANNELS list.
- Position channel values are multiplied by translationScaleToMeters. BVH does not standardize distance units; the initial default of 0.01 assumes centimeters and must be overridden for sources using another unit.
- OFFSET values are preserved in sourceSkeleton and scaled to meters. They are not currently used to calculate animation rest-pose correction.
- Frame timestamps are frameIndex * frameTime in seconds.
- BVH has no scale channel; scale tracks remain empty.

## Safety limits and validation

- Maximum input text: 256 MiB.
- Maximum hierarchy depth: 256.
- Maximum joints: 4096.
- Maximum channels per joint: 9.
- Maximum total channels: 65536.
- Maximum frames: 1,000,000.
- Maximum decoded frame-channel samples: 50,000,000.
- Frame time must be finite and positive.
- Every declared channel sample must be present and finite.
- Final clips must pass validateAnimationClip.

## Name mapping

The initial mapping is intentionally deterministic:
- Canonical bone names are case-insensitive.
- A namespace prefix before the last :, |, or / is ignored (for example mixamorig:Hips).
- Initial aliases: Pelvis/Hip -> Hips; LeftArm -> LeftUpperArm; LeftForeArm -> LeftLowerArm; LeftUpLeg -> LeftUpperLeg; LeftLeg -> LeftLowerLeg; corresponding right-side aliases; Chest and UpperChest.
- No fuzzy matching or inferred side mapping.

## Explicit non-goals of this increment

This importer is not yet a complete retargeter. It does not currently:
- use OFFSET values to calculate source rest-pose corrections;
- convert arbitrary source axis conventions to UVW's +Y-up/+Z-forward convention;
- scale limb lengths or normalize source/target proportions;
- distribute twist rotations;
- implement root-motion extraction/in-place conversion;
- perform IK cleanup or contact correction.

These belong to the Skeleton Profile and Animation Retargeting workstream. A BVH clip that passes this decoder still requires a compatible canonical rig/profile before reliable playback on a different skeleton.

## Required follow-up

1. Add explicit source coordinate-system profiles and axis conversion.
2. Capture source rest pose and calculate per-bone rest-pose correction.
3. Add target SkeletonProfile mapping and limb-length normalization.
4. Add root-motion policy, foot-contact handling, and optional IK post-processing.
5. Validate against a representative licensed BVH motion corpus and real UVW avatar playback.
