# Milestone 1E-B2 — BVH Surface Mapper

**Status:** Implementation committed to the Milestone 1E development branch. Build and test execution remain pending.

## Purpose

Map texel samples rasterized from a target mesh UV layout onto a geometrically nearby triangle of a source mesh. Each successful sample records source triangle ID, source barycentric coordinates, closest source position, normal agreement, distance, and confidence.

## Coordinate-space contract

Source and target positions must already use the same model coordinate space, orientation, and unit scale. This module does not estimate transforms, register meshes, infer anatomical landmarks, or distinguish semantically unrelated but spatially adjacent surfaces.

A production import pipeline must perform explicit alignment and should add region constraints (for example head, torso, left arm, right arm) before relying on proximity matching for full-body assets.

## Algorithm

1. Validate both meshes and the target sample list.
2. Build a median-split triangle BVH over non-degenerate source triangles.
3. Reconstruct each target sample's 3D point and normal from target triangle barycentrics.
4. Query the BVH for the nearest source triangle within the configured maximum distance.
5. Calculate source barycentrics and source normal.
6. Reject candidates whose signed normal dot product is below the configured threshold.
7. Emit a mapping record and a deterministic confidence estimate.

The BVH uses a longest-centroid-axis median split and configurable leaf size. Query traversal prunes nodes whose AABB lower-bound distance exceeds the best current candidate.

## Confidence

The current diagnostic score multiplies a linear distance falloff by a linear normal-agreement score. It is a heuristic for sorting and visualization, not a calibrated probability and not a guarantee of anatomical correspondence.

## Tests added

- Parallel planes with a known offset map to source triangles and return normalized barycentrics.
- Samples outside the maximum distance are rejected.
- Opposing surface normals are rejected.
- Invalid mesh indices and invalid target barycentrics are rejected.

## Limitations / follow-up

- No spatial registration or scale normalization.
- No semantic body-region constraints or left/right disambiguation.
- No UV texture sampling, image decoding, or BaseColor baking.
- No confidence calibration against production avatar datasets.
- Query allocates a small traversal stack per sample; optimize only after profiling representative meshes.
- Debug/Release builds and CTest have not been run in the current environment.
