# Milestone 1E-B1 — CPU UV Triangle Rasterizer

**Status:** Implemented on branch `milestone-1e-uv-rasterizer`; build and test execution are pending.

## Scope

This module rasterizes the target mesh's UV0 triangle list into texel-center samples. Each covered texel stores:

- integer target texture coordinates;
- the source triangle index in the target mesh;
- barycentric coordinates relative to that target triangle.

The module is CPU-only and depends only on the existing `MeshData` representation and GLM. It does not load image files, decode textures, create GPU resources, or invoke a renderer.

## Coordinate conventions

- UV origin is bottom-left.
- Raster output origin is top-left.
- UV0 must contain exactly one finite coordinate per mesh position.
- The first implementation accepts UV coordinates in the closed unit square [0, 1].
- Indices are interpreted as a non-empty triangle list.
- Sampling occurs at texel centers, not texel corners.
- A top-left fill convention assigns shared edge texels to one triangle, avoiding false overlap reports along ordinary adjacent triangle edges.

## Overlap policy

`UvOverlapPolicy::Reject` is the default. If two non-adjacent UV triangles claim the same texel, the report is invalid and records the overlap count.

`UvOverlapPolicy::KeepFirstTriangle` is an explicit deterministic fallback. The first triangle in index-buffer order owns the texel. This mode is useful for diagnostics but must not be treated as a repair for overlapping UV islands.

## Degenerate and invalid input

- Zero-area UV triangles are counted and skipped.
- Out-of-range indices and UV coordinates outside [0, 1] are counted and make the report invalid.
- Missing or mismatched UV0 data, empty/non-triangle index buffers, zero dimensions, and invalid tolerances are rejected.
- Degenerate triangles alone do not invalidate the whole report; callers can use the counter to decide whether the asset policy should reject them.

## Complexity and current limitations

The implementation visits the integer bounding rectangle of each UV triangle and tests texel centers. Work is proportional to the sum of triangle UV bounding-box areas, not merely the number of covered texels. Large or highly elongated UV triangles can therefore be expensive.

This stage deliberately does not implement:

- source-surface nearest-triangle search or BVH acceleration;
- texture sampling or BaseColor baking;
- UV island padding/dilation;
- UDIM or tiled UV coordinates;
- automatic repair of overlapping or invalid UV layouts.

These are separate stages. In particular, surface correspondence must not be inferred from UV overlap: it requires a geometric query in a shared, explicitly aligned model coordinate space.

## Tests added

`UvTriangleRasterizerTests.cpp` covers triangle coverage, normalized barycentric output, winding independence, invalid dimensions, invalid UV/index data, degenerate UV triangles, overlap rejection, and deterministic first-triangle ownership.

**Important:** tests have been added to CMake but have not yet been executed in a local Debug or Release build. Do not mark this milestone verified until both builds and CTest pass.
