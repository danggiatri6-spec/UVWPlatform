# Skeleton Profile and Animation Retargeting

## Status

Initial deterministic retargeting layer. This is a runtime-independent-of-source-format
API: BVH, glTF/GLB, and future importers must provide a source rest skeleton and
explicit canonical BoneID binding. It does not infer bone identity from names.

## Profile contract

A `SkeletonProfile` contains one entry per canonically mapped joint:

- stable `BoneID`
- source/target local rest transform
- segment length in meters, measured in model space from the nearest canonically
  mapped ancestor (intermediate helper joints are skipped)

Profiles may be partial. This is intentional: source BVH rigs commonly omit fingers,
toes, or other optional joints. Target avatar completeness remains the responsibility
of AvatarAsset validation and the target rig validator.

The runtime builder consumes `SkeletonDefinition` plus `CanonicalRigBinding`,
or validated per-bone profile data. The importer-side BVH adapter now converts its
preserved parent indices, offsets, canonical IDs, and source-axis correction into
the runtime profile. BVH unit conversion is applied by the importer before profile
construction. The importer compatibility API delegates its actual retarget operation
to the shared Avatar Runtime implementation.

## Retargeting rules

For each mapped track:

1. Rotation: extract source-local delta
   `delta = inverse(sourceRestLocal.rotation) * sourceAnimated.rotation`, then apply
   it to the target rest orientation:
   `targetAnimated.rotation = targetRestLocal.rotation * delta`. If an importer
   supplies a source-to-canonical axis correction, it is conjugated around the
   delta before application.
2. Translation: preserve the animated displacement from source rest and apply it to
   target rest. Non-root translation deltas are multiplied by the ratio of target to
   source canonical segment lengths, clamped by options. Root translation is unchanged
   by default; optional root scaling is explicit.
3. Scale: omitted by default, leaving target bind scale in control. When explicitly
   enabled, source scale ratios are applied to target rest scale.
4. Tracks without a source or target profile entry are skipped with a diagnostic.
   No fuzzy name matching or silent bone substitution is performed.

The output remains a regular `AnimationClip` and can be passed to the existing
AnimationGraph/AnimationGraphPlayer path.

## Current limitations (must not be mistaken for completed retargeting)

- The BVH adapter is implemented, but equivalent profile adapters for GLB source
  skeleton metadata and other formats remain to be added.
- Segment length is a single scalar distance; it does not yet model anatomical axis
  remapping, non-uniform limb scaling, twist-bone distribution, IK end-effector
  correction, or contact/foot locking.
- Canonical IDs must already be assigned by a deterministic importer mapping.
- No automatic retargeting calibration from a photo or mesh geometry is performed.
- Synthetic unit tests do not replace validation with real BVH/GLB clips and real
  avatar meshes in a rendered scene.

## Validation

`SkeletonProfileTests.cpp` covers partial source rigs, differing rest orientations,
limb-length scaling, source-axis conjugation, first-key translation references,
unmapped-bone diagnostics, and invalid input rejection. Importer tests additionally
exercise the BVH adapter's translation-delta compatibility path. CI must
compile and execute these tests on Windows and Ubuntu before this milestone is marked
complete.
