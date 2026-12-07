# Milestone 1E-B3 — CPU BaseColor Baker

**Status:** Implementation committed to the Milestone 1E development branch. Build and test execution remain pending.

## Purpose

Bake a decoded source BaseColor image into the target UV layout using the surface correspondences produced by 1E-B2.

## Data flow

1. Consume source mesh UV0 and a decoded, tightly packed RGBA8 source image.
2. Consume the target UV texel samples and their BVH surface mapping report.
3. For each mapped target texel, interpolate source UV from the source triangle and source barycentric coordinates.
4. Bilinearly sample the source image.
5. Interpolate RGB in linear light, preserving the declared image encoding on output.
6. Write target RGBA8 pixels and a separate coverage mask.

## Image conventions

- Source and output images use top-left row storage.
- Mesh UV coordinates use bottom-left origin.
- Source image is already decoded; this module does not read PNG/JPEG/WebP files.
- Source and output color encoding is either sRGB or linear and is retained by the bake.
- UVs outside [0, 1] are rejected; no wrap or UDIM behavior is implemented.
- Unmapped texels remain zero-filled and are marked uncovered in the coverage mask.

## Important limitations

- This is geometric texture transfer, not anatomical registration.
- No UV dilation/padding or seam healing is implemented yet.
- No normal, roughness, AO, metallic, or emissive channels are baked.
- No image file decoder/encoder is included.
- The mapping report must correspond to the same target UV rasterization dimensions passed to the baker.
- Debug/Release builds and CTest have not been run in the current environment.

## Tests added

- Bake a constant sRGB source image through a known plane-to-plane mapping.
- Verify mapped pixels preserve the source RGBA values.
- Reject malformed image storage and out-of-range output texel coordinates.
