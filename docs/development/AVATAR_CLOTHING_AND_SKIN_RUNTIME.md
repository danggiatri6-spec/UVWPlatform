# UVW Skin and Garment Runtime Contract

Status: implementation foundation; local build, tests, CTest and Viewer validation intentionally deferred.
Branch: `feature/mpfb2-glb-morph-import`

## SkinPackage UV channels

Each `zones.HeadSkin` or `zones.BodySkin` object may declare `texCoordSet` with values 0, 1, or 2. Newly-authored UVW packages should declare it explicitly. Legacy `uvw-skin-override-v1` packages that omit it retain historical UV0 behavior. Direct runtime material overrides that leave the field unset inherit the target material's original texture channel.

An explicitly requested channel must exist on every mesh/submesh using the target material. The Viewer reads the channel from `RuntimeSkinOverride` instead of forcing SkinPackage textures onto UV0.

Recommended mapping: legacy MakeHuman Skin = UV0; UVW HeadSkin = UV1; UVW BodySkin = UV2.

## Garment Refit

`ClothingFitBinding` remains appearance metadata and does not modify `MeshData` or `SkinningData`. Each garment vertex references three body vertices and barycentric weights. New bindings carry target topology ID, vertex/index counts and a 64-bit FNV-1a fingerprint over vertex count, index count and ordered index values. The fingerprint identifies topology, not vertex positions.

New .mhclo-derived bindings should use `normalOffsetDistance`, applied along the referenced triangle's current deformed normal after body Morph POSITION deltas and barycentric interpolation. Legacy vector `normalOffset` remains additive. Degenerate triangles, invalid indices, non-finite offsets or invalid barycentric weights fail refit.

The current evaluator is morph-aware. Full pose/skinning-aware garment deformation and importer-side .mhclo conversion remain subsequent work.

## Body Mask

A `HiddenFaceGroup` is accepted only when its topology ID matches the AvatarAsset topology standard, vertex/index counts match, its FNV-1a fingerprint matches, and its index range is triangle-aligned and in bounds. Legacy unversioned groups are ignored.

RuntimeAppearanceState keeps each visible item's validated groups independently and rebuilds per-mesh triangle masks by bitwise OR. Toggling one garment removes only its contribution; overlapping masks from other visible garments remain active. The shared AvatarAsset remains immutable.

The Viewer skips masked body triangles and skips meshes owned exclusively by hidden appearance items. The importer/authoring pipeline must populate each garment item's `meshIndices`.

## Boundaries

- No generic Avatar format importer expansion.
- No mutation of shared AvatarAsset at runtime.
- No full clothing editor or cloth simulation.
- No automatic Body Mask generation in this batch.
- No local build, test, CTest, or Viewer validation was performed, as requested.
