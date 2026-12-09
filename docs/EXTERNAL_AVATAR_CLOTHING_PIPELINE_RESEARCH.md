# External Avatar and Clothing Pipeline Research

Date: 2026-12-06

This note records implementation findings from public source repositories and maps them to UVW's current MPFB2/GLB pipeline. It is an engineering comparison, not a claim that the external projects provide drop-in components.

## 1. Primary reference: MPFB2 / MakeHuman

Repository: https://github.com/makehumancommunity/mpfb2

MPFB2 is the closest match to UVW's clothing problem. Its clothing pipeline is not a nearest-vertex-only transfer. It separates authoring, fitting, rig-weight transfer, and body masking.

### 1.1 MHCLO is a barycentric attachment format

Sources:
- https://github.com/makehumancommunity/mpfb2/blob/master/docs/fileformats/mhclo.md
- https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/entities/clothes/mhclo.py
- https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/services/clothesservice.py

Each garment vertex has either:
- an exact mapping to one basemesh vertex; or
- a mapping to three basemesh vertices, three barycentric weights, and an object-space offset.

For a weighted row, the fitted garment position is the weighted sum of the three current body positions plus the scaled offset. This is the correct core model for keeping clothing attached to a morphing body.

The MPFB2 fitter first creates a temporary shape key from the current mix of all body shape keys, then evaluates the fit against those resulting body positions. UVW's body-morph-delta input to ClothingFitEvaluator is conceptually aligned with that process.

### 1.2 Scale references are part of the fit, not decoration

MHCLO can carry x_scale, y_scale, and z_scale references. Each stores two body vertex IDs and a reference distance. MPFB2 measures the corresponding current body distance and scales the MHCLO offset component by that ratio. The Y/Z component exchange in MPFB2 is caused by its Blender Z-up versus MakeHuman Y-up conversion.

UVW stores these references in ClothingFitBinding and calculates per-axis scale from the current morphed body. The GLB basis must remain explicitly defined as MakeHuman/glTF Y-up for this mapping to remain correct. Do not add an extra Y/Z swap in UVW unless the export contract itself changes.

MPFB2 also has a basemesh scale_factor fallback when scale references are absent. That value is Blender object metadata, not recoverable from an MHCLO file alone. UVW should either require baked object scale or explicitly export the scale factor in GLB metadata; it must not silently guess it.

### 1.3 Bone weights are transferred through the same mapping

Source:
- https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/services/clothesservice.py

For each garment vertex, MPFB2 accumulates each mapped body vertex's bone-group weight multiplied by that mapping's barycentric weight, then divides by the sum of the barycentric weights. It also carries Rigify deform and mask groups. MPFB2 drops very small positive weights for speed.

UVW's MHCLO importer already performs barycentric influence interpolation. UVW additionally preserves signed extrapolated weights used by some real clothing assets; that is a useful capability and should not be replaced with MPFB2's positive-only thresholding. Keep validation for finite weights and normalized total influence.

### 1.4 Body hiding is a conservative face mask

MPFB2 turns delete_verts into a vertex group and applies a MASK modifier. Its conservative rule removes any selected vertex that touches a partially selected face. This avoids cutting across a face and leaving visual artifacts. UVW's current conservative hidden-face generation follows the same safety principle.

### 1.5 MakeClothes has a real authoring algorithm

Sources:
- https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/entities/clothes/vertexmatch.py
- https://github.com/makehumancommunity/mpfb2/blob/master/src/mpfb/entities/meshcrossref.py
- https://github.com/makehumancommunity/mpfb2/blob/master/docs/ui/create_assets/makeclothes.md

MPFB2 builds a reusable cross-reference cache for the basemesh. Its MakeClothes workflow documents that the cache maps every vertex of every possible basemesh pose back to the base geometry. It is an expensive one-time operation, then reused for garment authoring.

The VertexMatch authoring path tries several strategies:
1. EXACT: match a garment vertex to a basemesh vertex within a small tolerance, constrained to the corresponding vertex group.
2. RIGID_GROUP: when a matching body-part group contains exactly three vertices, derive a fit from those three.
3. SIMPLE_FACE: choose a nearby face when the garment point is plausibly inside/near it and all face vertices belong to the same body-part group.
4. EXTENDED_FACE: search a wider set of candidate faces when simpler strategies fail.

MeshCrossRef precomputes vertex coordinates, KD trees, faces, face medians/normals, adjacency, and vertex-group membership. This is substantially more robust than blindly selecting the nearest three body vertices.

There are important upstream limitations, so this is a strategy reference rather than a component to port blindly: the current SIMPLE_FACE code leaves its normal-angle check as TODO; EXTENDED_FACE currently assigns an angle of 0.0 and therefore does not yet perform the documented normal-angle rejection; and the legacy barycentric bake divides by its triangle determinant without an explicit degeneracy guard. UVW's authoring implementation should improve these points with a real closest-point/plane projection, non-degenerate triangle checks, normal alignment limits, and explicit bounds for extrapolated weights.

**UVW recommendation:** build a Blender-side MHCLO authoring utility that reuses the MPFB2 matching concepts and produces the same MHCLO rows. Do not try to make the runtime importer infer clothing correspondence. Authoring should fail on ambiguous topology/part membership rather than silently generate a bad garment binding.

### 1.6 MHCLO parser compatibility finding and UVW correction

The MHCLO format document and MPFB2 parser agree on several easily misread rules:
- The integer after `verts` is a reserved starting-index argument. MPFB2 parses it but ignores its value and starts fit records at zero. It is **not** a fit-record count.
- A blank line ends a section.
- A standalone `#` comment, `material`, and `vertexboneweights...` metadata are handled before section rows and do not end the active section.
- The first other non-numeric row ends the section and is consumed/discarded. Thus `name` inside a `verts` block ends that block.
- `delete_verts` must be separated from the preceding vertex rows by a blank line; otherwise it is consumed as the vertex-section terminator.

UVW's audit tool previously treated the `verts` argument as a declared record count and accepted `name` inside the active vertex section. Both behaviors contradicted MPFB2. The Python audit parser and C++ runtime parser have now been aligned to the upstream token/section rules, and regression tests cover the reserved argument and section terminators.

## 2. Overte: runtime skeleton, skinning, and morph targets

Repository: https://github.com/overte-org/overte

Relevant source:
- https://github.com/overte-org/overte/blob/master/libraries/model-serializers/src/GLTFSerializer.cpp
- https://github.com/overte-org/overte/blob/master/libraries/avatars-renderer/src/avatars-renderer/SkeletonModel.cpp
- https://github.com/overte-org/overte/blob/master/libraries/avatars-renderer/src/avatars-renderer/Avatar.cpp

Overte's glTF serializer reads:
- JOINTS_0 and WEIGHTS_0 vertex attributes;
- skin inverse-bind matrices;
- morph target POSITION data and blendshape mappings.

Its SkeletonModel explicitly enables dual-quaternion skinning for avatars. Avatar runtime then supplies joint state and blendshape coefficients to the skeleton model.

This is a useful runtime reference for UVW's glTF ingestion and rendering contracts. It does **not** provide MPFB-style MHCLO fitting or garment authoring; clothing correspondence still needs its own data model and evaluator.

**UVW recommendation:** keep garment fitting as an asset/runtime subsystem independent of the renderer's skinning implementation. Continue importing standard glTF skin/morph data, and make the garment's topology binding explicit rather than relying on render vertex order.

## 3. Khronos glTF-Blender-IO: stable custom source IDs

Repository: https://github.com/KhronosGroup/glTF-Blender-IO

Sources:
- https://github.com/KhronosGroup/glTF-Blender-IO/blob/main/docs/blender_docs/scene_gltf2.rst
- https://github.com/KhronosGroup/glTF-Blender-IO/blob/main/addons/io_scene_gltf2/__init__.py

The Blender exporter can export custom mesh attributes whose names begin with an underscore when the Attributes option is enabled. Object custom properties can be exported as glTF extras when Custom Properties is enabled. This supports UVW's current pattern:
- POINT-domain integer `_UVW_SOURCE_VERTEX_ID` for each exported render vertex;
- per-mesh/per-primitive extras carrying topology ID, version, and source vertex count.

The exporter documentation also warns that UV seams and flat-shaded edges can split one Blender vertex into multiple glTF render vertices. This is exactly why UVW must preserve a source ID on every split render vertex and must never assume a glTF render index is a source OBJ index.

## 4. VRM 1.0: humanoid semantics on top of glTF

Specification: https://github.com/vrm-c/vrm-specification/tree/master/specification/VRMC_vrm-1.0

VRM explicitly layers a humanoid model definition over glTF. It standardizes the mapping from human body parts to glTF nodes and documents expression/morph-target naming and update ordering. It is useful as an interoperability reference for canonical bone names, expression semantics, and Y-up model-space assumptions.

VRM does not define a general clothing refit format. UVW should treat VRM humanoid metadata as an optional import/export adapter, not as a replacement for MHCLO-style garment fit data.

## 5. Recommended UVW work order

1. **Finish MHCLO compatibility first.** Keep the parser regression tests and compare representative real MPFB2 files, especially files with metadata inside the fit block and with delete_verts sections.
2. **Validate scale/coordinate behavior with real assets.** Export one body and one garment from MPFB2, use non-unit morphs, and compare UVW's fitted positions with MPFB2's Blender result. This is the highest-value parity test.
3. **Add a MakeClothes-style authoring helper.** Use KD-tree and face-based matching with body-part group constraints; export MHCLO + companion OBJ and the UVW source-topology sidecar metadata.
4. **Retain strict source-topology mapping.** UV seam splits must fan out to all render vertices sharing a source ID. Weighted fits must resolve to one unambiguous source triangle.
5. **Keep signed weight support.** Validate it with real MHCLO/MHW garments and ensure normalization remains stable.
6. **Add a golden garment fixture set.** Include exact matches, weighted triangles, scale references, signed extrapolation, delete_verts, split seams, multiple materials, and body morph extremes.
7. **Only then expand runtime presentation features.** Material/skin customization and VRM metadata should build on the validated mesh/skeleton contract, not bypass it.

## 6. Scope and evidence limits

The external source code was inspected directly, but this research does not claim a real MPFB2 Blender export, a UVW Viewer visual pass, or parity measurements between the two applications. Those require the local Blender/Viewer acceptance environment and actual asset files.
