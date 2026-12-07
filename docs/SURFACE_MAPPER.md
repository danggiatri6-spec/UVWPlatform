# Milestone 1E-B2 — BVH Surface Mapper

**Status:** BVH nearest-surface mapping and optional fail-closed semantic region filtering are implemented on the Milestone 1E development branch. CI status is tracked by the branch's latest GitHub Actions run.

## Purpose

Map texel samples rasterized from a target mesh UV layout onto a geometrically nearby triangle of a source mesh. Each successful sample records source triangle ID, source barycentric coordinates, closest source position, normal agreement, distance, and confidence.

## Coordinate-space contract

Source and target positions must already use the same model coordinate space, orientation, and unit scale. This module does not estimate transforms, register meshes, infer anatomical landmarks, or distinguish semantically unrelated but spatially adjacent surfaces.

A production import pipeline must perform explicit alignment. Region-constrained mode is available and requires caller-supplied semantic IDs for every source triangle and target UV sample plus an explicit allow-list of target-to-source region pairs. Region IDs are opaque non-zero integers at this layer; the mapper does not depend on the Skin UV profile module or define a canonical anatomy taxonomy.

## Algorithm

1. Validate both meshes and the target sample list.
2. Build a median-split triangle BVH over non-degenerate source triangles.
3. Reconstruct each target sample's 3D point and normal from target triangle barycentrics.
4. Query the BVH for the nearest source triangle within the configured maximum distance.
5. Calculate source barycentrics and source normal.
6. Reject candidates whose signed normal dot product is below the configured threshold.
7. Emit a mapping record and a deterministic confidence estimate.

The BVH uses a longest-centroid-axis median split and configurable leaf size. Query traversal prunes nodes whose AABB lower-bound distance exceeds the best current candidate.

## Semantic region constraints

Set `requireRegionConstraints` and provide:

- Exactly one non-zero `sourceTriangleRegionIds` entry per source triangle (in index-buffer triangle order).
- Exactly one non-zero `targetSampleRegionIds` entry per target UV sample (same order as the sample span).
- A non-empty `compatibleRegions` allow-list of explicit target-region/source-region pairs.

The allow-list is applied while examining BVH leaf candidates, before geometric closest-point evaluation. A candidate from a disallowed region is never eligible, even if it is spatially closer. There is no automatic fallback to unrestricted search. Missing arrays, zero IDs, or an empty allow-list invalidate the request; a target sample with no allowed candidate remains unmapped and makes the report incomplete.

Each sample reports its requested region and matched source region. The report also counts rejected region candidates. This is an enforcement mechanism for caller-authored region labels, not a method for discovering anatomical regions or validating that labels are anatomically correct. Left/right isolation is achieved only when the caller supplies distinct IDs and omits cross-side pairs. Neck/head/body transition policy likewise belongs in the explicit compatibility allow-list.

When region constraints are disabled, legacy global-nearest behavior remains unchanged for compatibility with existing callers.

## Confidence

The current diagnostic score multiplies a linear distance falloff by a linear normal-agreement score. It is a heuristic for sorting and visualization, not a calibrated probability and not a guarantee of anatomical correspondence.

## Tests added

- Parallel planes with a known offset map to source triangles and return normalized barycentrics.
- Explicit region allow-lists filter candidates during BVH leaf search.
- Forbidden-region-only candidates remain unmapped; there is no unrestricted fallback.
- Missing region metadata and invalid region IDs fail closed.
- Samples outside the maximum distance are rejected.
- Opposing surface normals are rejected.
- Invalid mesh indices and invalid target barycentrics are rejected.

## Limitations / follow-up

- No spatial registration or scale normalization.
- No automatic anatomical segmentation, canonical region taxonomy, or validation of caller-supplied region labels.
- No UV texture sampling, image decoding, or BaseColor baking.
- No confidence calibration against production avatar datasets.
- Query allocates a small traversal stack per sample; optimize only after profiling representative meshes.
- Debug/Release builds and CTest have not been run in the current environment.
