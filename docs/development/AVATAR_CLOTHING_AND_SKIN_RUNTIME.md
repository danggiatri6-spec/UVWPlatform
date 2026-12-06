# UVW Skin and Garment Runtime Contract

Status: implementation foundation with strict SkinPackage JSON validation; local build, tests, CTest and Viewer validation remain required.
Branch: `feature/mpfb2-glb-morph-import`

## SkinPackage UV channels

Each `zones.HeadSkin` or `zones.BodySkin` object may declare `texCoordSet` with values 0, 1, or 2. Newly-authored UVW packages should declare it explicitly. Legacy `uvw-skin-override-v1` packages that omit it retain historical UV0 behavior. Direct runtime material overrides that leave the field unset inherit the target material's original texture channel.

An explicitly requested channel must exist on every mesh/submesh using the target material. The Viewer reads the channel from `RuntimeSkinOverride` instead of forcing SkinPackage textures onto UV0.

MPFB2 baseline: HeadSkin = UV0 and BodySkin = UV0 when HeadMat/BodyMat are
material partitions over the same MakeHuman UV layout. UV1/UV2 are optional
explicit authoring choices and must exist on every primitive using that role.

## Garment Refit

`ClothingFitBinding` remains appearance metadata and does not modify `MeshData` or `SkinningData`. Each garment vertex references three body vertices and barycentric weights. Bindings carry vertex/index counts and a 64-bit FNV-1a fingerprint over vertex count, index count and ordered index values. They distinguish `targetTopologyId` (UVW native topology, optional) from `targetSourceTopologyId` / `targetSourceTopologyVersion` (imported MPFB2 basemesh identity). The fingerprint identifies topology, not vertex positions. Source-indexed MHCLO fitting requires exactly one `basemesh` declaration containing a single topology ID; duplicate declarations and extra tokens are rejected.

The MHCLO importer reads exact one-index mappings and weighted nine-field mappings. When multiple render vertices carry the same _UVW_SOURCE_VERTEX_ID (for example, a UV seam split), their base positions and, when body SkinningData is present, their sorted joint/weight influence sets must agree within a 1e-6 tolerance; inconsistent duplicates are rejected instead of selecting an arbitrary seam copy for exact-index fitting or garment skin-weight interpolation. Its source offset is a 3D vector, not merely a normal distance. The importer projects that vector into the base triangle's tangent/bitangent/normal frame and stores the coefficients in `surfaceFrameOffset`; refit reconstructs the offset in the deformed triangle frame after body Morph POSITION deltas and barycentric interpolation. UVW-authored `normalOffsetDistance` remains available as an additional normal-only offset. Legacy world-space `normalOffset` remains additive.

When the body has SkinningData, the importer also barycentrically interpolates every body's vertex influence set onto each garment vertex, combines duplicate joints, normalizes the result and preserves variable influence counts. Companion `.mhw` JSON overrides are applied in MPFB2 order with per-bone-group replacement semantics, while non-deforming `mhmask-*` groups are ignored. The importer converts `delete_verts` into contiguous triangle-index ranges only when all three vertices of a body triangle are in the deletion set. This conservative face-selection rule avoids hiding boundary triangles which still contain visible vertices. Each generated fit and mask carries topology identity and fingerprint metadata. Degenerate triangles, invalid indices, non-finite offsets or invalid barycentric weights fail import/refit.

For imported MPFB2 GLBs, the source topology ID/version on `MeshData` is sufficient; MHCLO fitting does not require fabricating a NativeMakeHuman manifest. After the body and clothing meshes (and body SkinningData, when available) have been added, `AvatarAssetBuilder::addMhcloClothingBinding` adds the AppearanceEntry and automatically attaches the generated clothing SkinningData. The companion clothing mesh must already be imported; the MHCLO parser does not parse OBJ geometry.

Runtime fit and deformation evaluation are transactional:
`ClothingFitEvaluator::evaluateClothingMesh` computes into a private temporary
vertex buffer and replaces the caller's output only after every vertex passes
index, weight, offset, and finite-position checks. `RuntimeMeshDeformer::evaluate`
builds position, normal, and tangent streams privately and publishes all three
only after every vertex has skinned successfully. A failed fit or deformation
leaves the caller's previous output unchanged, so no partially refitted or
partially skinned garment is exposed. The deformer also rejects non-finite
morph-adjusted inputs and non-finite post-skinning position/normal/tangent
streams before publishing any output.

## Body and garment morph evaluation order

For a fitted garment, runtime evaluation first accumulates the body's active Morph
Target deltas and uses the morphed body vertex positions to rebuild each fitted
garment vertex and its dynamic surface-frame offset. It then evaluates Morph
Targets bound to the garment mesh and adds those garment-local deltas to the
fitted positions exactly once. The combined garment geometry is used to rebuild
normals/tangents before the garment's own interpolated skin weights are applied.
Body Morph deltas are therefore inputs to surface fitting, not a second additive
delta on the garment; garment-local Morph Targets remain a separate authored
deformation layer. This ordering does not infer or synthesize garment Shape Keys
from body Shape Keys: authoring/export must provide any garment-local deltas that
are required for a particular body slider.

## Appearance item identity

Every `AppearanceEntry` must have a non-empty, asset-unique `itemId`.
Runtime appearance operations address items by this identifier; duplicate IDs
would collapse distinct garments onto one lookup entry and make visibility or
material changes ambiguous. `AvatarAssetValidator` rejects empty or duplicate
IDs before an asset can become a ready runtime instance.

## Body Mask

A `HiddenFaceGroup` is accepted only when either its UVW native topology ID or imported source topology ID/version matches the target mesh, vertex/index counts match, its FNV-1a fingerprint matches, and its index range is triangle-aligned and in bounds. Legacy unversioned groups are ignored.

RuntimeAppearanceState keeps each visible item's validated groups independently and rebuilds per-mesh triangle masks by bitwise OR. The mask is a derived union, not a reference-counted accumulator: duplicate or overlapping groups produce the same hidden result, and every visibility change clears and rebuilds the union from currently visible items. Toggling one garment therefore removes only its contribution; overlapping masks from other visible garments remain active. Repeated hide/show transitions must not leave stale mask bits. Garment mesh visibility is evaluated separately as the OR of all owning appearance items' visibility, so a shared mesh remains visible while any owner is visible. The shared AvatarAsset remains immutable.

The Viewer skips masked body triangles and skips meshes owned exclusively by hidden appearance items. The importer/authoring pipeline must populate each garment item's `meshIndices`. MHCLO `delete_verts` follows MPFB2's conservative rule: first identify every body triangle that is only partially covered by the requested delete-vertex set, then remove all vertices of those partial faces from the delete group. Only triangles whose three vertices remain in the conservative group become `HiddenFaceGroup` ranges. This avoids cutting a shared boundary vertex when an adjacent face would otherwise be only partly removed.

MHCLO `x_scale`, `y_scale`, and `z_scale` records each contain two basemesh vertex indices and a reference distance. MPFB2 `ClothesService` computes `x_size = abs(Blender X pair delta) / x_scale.distance`, `y_size = abs(Blender Z pair delta) / y_scale.distance`, and `z_size = abs(Blender Y pair delta) / z_scale.distance`, then adds the Blender-space offset `(offset.x*x_size, offset.y*z_size, offset.z*y_size)` directly to the barycentric anchor. The MHCLO parser converts file offsets from MakeHuman Y-up to Blender Z-up as `(d0, -d2, d1)`; converting the refit result back to UVW's MakeHuman Y-up basis yields `(d0*x_size, d1*y_size, d2*z_size)`. Thus UVW's MakeHuman-basis component mapping is X uses `x_scale`, Y uses `y_scale`, and Z uses `z_scale`, with absolute coordinate differences making the Y/Z sign conversion immaterial. The offset remains in object-space; it is not rotated with the surface triangle frame and the garment's entire vertex positions are never globally scaled. UVW parses all three references, resolves their source indices through split render-vertex mappings, retains each original MHCLO offset, and computes the axis factors from current body positions including active body Morph deltas. It applies the component-wise scaled offset directly after the barycentric anchor, matching MPFB2's refit order. MHCLO files without axis records retain the direct object-space offset with unit scale. Partial/duplicate/invalid references and unmapped source vertices fail import; Runtime also rejects incomplete or duplicate axis metadata. This implementation still requires local build/tests and comparison against real MPFB2 assets and Viewer output.

## Garment tangent refit

When a garment has UV0 and source tangents, the runtime rebuilds tangent directions from the refitted garment positions and UV0 before skinning. The recomputed tangent is orthogonalized against the refitted normal, and an optional per-vertex handedness override is carried through the deformer before skinning. This is deliberately limited to UV0: a single per-vertex tangent stream cannot simultaneously represent multiple material normal-map UV sets. Garments without UV0 or source tangents retain their imported tangent data. This path still requires local tests and Viewer validation with normal-mapped clothing.

## Boundaries

- No generic Avatar format importer expansion.
- No mutation of shared AvatarAsset at runtime.
- No full clothing editor or cloth simulation.
- No automatic Body Mask generation from arbitrary garment geometry; MHCLO `delete_verts` is converted into explicit source-topology-bound body mask ranges.
- No local build, test, CTest, or Viewer validation was performed, as requested.


## MHW custom clothing weights

UVW accepts MPFB2 .mhw JSON as an optional companion input to AvatarAssetBuilder::addMhcloClothingBinding. The importer reads the weights object and [vertexIndex, weight] pairs; duplicate vertex records within one group are accumulated, matching MPFB2's additive vertex-group assignment. Distinct source group names that resolve to the same UVW joint are also combined before replacing that joint's existing influences. Vertex indices are validated for bone and non-bone groups alike. Metadata is ignored. Bone groups resolve against the actual UVW Deform Skeleton by exact name, DEF- prefix fallback, or a UVW Canonical Rig bone name. It never creates joints or imports a foreign skeleton.

For each recognized group, UVW removes that joint's interpolated assignment from every garment vertex and applies only the listed assignments. This reproduces MPFB2 group-local replacement: vertices omitted from the group lose that joint's influence. An empty recognized group therefore clears that joint from every garment vertex. Non-bone groups, including MPFB2 `mhmask-*` groups and unresolved names, are preserved as vertex/weight pairs under `SkinningData.extensions["MPFB_mhw"].groups` with the same per-group replacement behavior across sidecar layers. They are not yet interpreted by UVW Runtime (notably `mhmask-preserve-volume` and `mhmask-subrig`); preserving them prevents silent source-data loss while those semantics remain out of scope. Variable influence counts remain supported. MHW sidecar layers are applied in order without intermediate normalization; a later file can restore a vertex temporarily cleared by an earlier group. After all layers, the Builder performs one algebraic per-vertex normalization (preserving signed MHCLO extrapolation) before asset validation. Both override application and final normalization validate the CSR offset array (zero start, exact terminal influence count, monotonic in-range offsets) before reading or rebuilding per-vertex influences; malformed layouts fail without mutating the caller's SkinningData.

The Builder accepts either one MHW JSON document or an ordered span of documents. The asset-loading layer performs sidecar discovery and supplies the layers in MPFB2 order: NAME.mhw, NAME.force.mhw, then the first applicable rig-specific fallback. Each document is applied sequentially, so a later file can replace the same bone group from an earlier file. Sidecar filename discovery remains outside this parser. Groups that do not map to a UVW native deform joint are not converted into foreign runtime bones.


### MHW sidecar discovery

`MhwSidecarResolver::resolveExisting(mhcloPath, rigType)` discovers existing sidecars adjacent to the MHCLO file in MPFB2 order: `<stem>.mhw`, `<stem>.force.mhw`, then the first existing rig-specific file. `rigify_generated` is normalized to `rigify`; fallback pairs match MPFB2 (`default_no_toes` → `default`, `rigify.human` ↔ `rigify.human_toes`). Unknown rig types do not load a rig-specific sidecar. Rig type tokens are restricted to ASCII letters, digits, underscore, hyphen and dot, and any `..` sequence or path separator is rejected. File-backed Builder entry points fail closed for invalid rig tokens; direct resolver calls retain valid common `.mhw` and `.force.mhw` layers but never construct a rig-specific path from an invalid token. The resolver returns paths only; the asset-loading caller remains responsible for reading their contents and passing the ordered JSON layers to `AvatarAssetBuilder`.


### File-backed MHCLO import entry

`AvatarAssetBuilder::addMhcloClothingBindingFromFiles()` is the file-backed integration entry: it reads the MHCLO text, resolves adjacent MHW sidecars with `MhwSidecarResolver`, reads them in MPFB2 order, and forwards the ordered JSON layers to the existing transactional builder path. The caller supplies the rig type and already-imported garment/body mesh indices. It does not discover or import the companion OBJ; mesh import remains a separate preceding step.


### Companion OBJ and MHMAT import

File-backed MHCLO references are constrained to their owning asset directory.
The MHCLO `obj_file` and `material` entries must be relative paths contained
inside the MHCLO directory; MHMAT texture references must be relative paths
contained inside the MHMAT directory. Absolute paths and Windows drive-qualified
references are rejected on every platform. Resolution uses canonical filesystem
paths, so both lexical traversal (for example `../outside.obj`) and symlink
redirection outside the bundle are rejected. The same canonical containment
check is applied to discovered MHW sidecars, preventing an adjacent symlink
from redirecting a sidecar read outside the garment bundle. Referenced targets
must exist as regular files. A rejected reference leaves the Builder's existing meshes,
materials, resources, skinning and appearance entries unchanged, and does not
publish a garment mesh index.

The new `addMhcloClothingAssetFromFiles()` entry reads the `obj_file` and optional `material` keys relative to the MHCLO directory, imports the companion OBJ, appends its mesh and material data to the existing AvatarAsset, then applies MHCLO fitting and ordered MHW sidecars. The caller supplies only the existing body mesh index; the builder allocates the garment mesh index.

The MHMAT bridge maps a bounded PBR subset into UVW MaterialData: diffuseColor, metallic, roughness, opacity, transparency, backfaceCull, diffuse/base-color, normal, AO and emission texture references. MPFB2's separate roughness and metallic map paths are retained in material extension metadata because UVW currently exposes a single packed metallic-roughness texture slot; they are not falsely treated as a packed texture. Texture paths remain external ResourceRefs relative to the MHMAT directory; image decoding and GPU upload remain the resource/render backend's responsibility. MHMAT shader-only settings, SSS controls, bump/displacement and material blending are not yet represented by the UVW MaterialData model. When MHMAT is declared, it is applied to all OBJ submeshes for that MHCLO; without it, OBJ usemtl groups and their material names are retained.

The import entry rolls back newly appended garment mesh/material/resource/skinning/appearance state if sidecar loading or MHCLO binding fails. It does not yet import nested blendMaterial dependencies or convert legacy bump maps into normal maps.


### Current Viewer material coverage

The current Windows MPFB2 preview resolves external file-backed ResourceRefs lazily when a submesh is drawn. Its fixed-function OpenGL path samples only MaterialData base-color textures and applies baseColorFactor. Explicit MHMAT diffuseColor values bypass the semantic-role fallback tint. The current preview does not yet shade normal maps, roughness/metallic maps, AO, emission, or transparent/alpha-blended materials; these values may be imported/preserved in the asset model but must not be described as visually supported until the renderer is upgraded and verified.

### MPFB2 UV0 baseline

Separate HeadSkin and BodySkin images do not require separate UV sets when a
GLB uses HeadMat/BodyMat material partitions: both materials may address the
same MakeHuman UV0 layout while sampling different images. The MPFB2 body-bundle
builder therefore defaults both SkinPackage zones to UV0. UV1/UV2 remain
supported for assets that explicitly author those channels; applying a package
with a missing requested channel fails before appearance state changes.

### SkinPackage parser hardening

The runtime parser rejects trailing non-whitespace after the root JSON object, duplicate JSON keys at the manifest, zones-object, and zone-property levels, zones with an empty `baseColorUri`, and malformed Unicode escapes (including unpaired UTF-16 surrogates), malformed primitive values in preserved extension fields, and excessive JSON nesting. Valid `\\uXXXX` escapes and surrogate pairs are decoded to UTF-8 for international skin names. SkinPackage application also requires a unique HeadSkin and/or BodySkin semantic material slot; duplicate role matches fail closed rather than choosing the first material. Explicit UV channels remain restricted to UV0-UV2. These checks prevent ambiguous manifests from being accepted differently by separate tooling layers. Regression coverage lives in `source/avatar_runtime/tests/AvatarRuntimeTests.cpp` under `[runtime][skin_package][validation]`.

### Viewer skin texture cache and decode failure

The V0 preview texture cache key includes the logical resource ID plus URI, SHA-256 and byte length (and a byte hash for embedded payloads without SHA-256). A package may retain its `skinId` while changing its image files, so caching by resource ID alone would incorrectly keep displaying the previous skin. Runtime HeadSkin/BodySkin base-color decode or GPU upload failure now aborts preview initialization with the affected material index and URI instead of silently falling back to a flat material color; the Viewer exits with a dedicated failure code rather than continuing to render a misleading fallback. The Viewer validation log also records each mesh's submesh material index, material name, semantic role and index range, so HeadSkin/BodySkin-to-garment material aliasing can be diagnosed from the real imported GLB. This is a V0 preview guarantee; it does not imply a general asynchronous UAS texture service.

### MHCLO source-triangle lookup complexity

The importer builds a source-topology triangle index once per garment binding. Weighted MHCLO vertex records now resolve their sorted source-vertex triplet through a hash lookup instead of rescanning every body triangle for every garment vertex. Duplicate render triangles that collapse to the same source-topology triplet are marked ambiguous and rejected, preserving the previous fail-closed behavior for seam-split topology. Regression coverage is in `AvatarImportTests.cpp` under `[clothing][mhclo][topology]`.


### Morph evaluation cache and garment refit invalidation

`RuntimeMorphState` exposes a monotonic revision that advances when a Morph Target or expression weight actually changes, when weights are reset, and when the state is cleared/reinitialized. `AvatarInstance` keeps an instance-local cache of per-mesh `MeshMorphDeltaBuffer` values keyed by mesh index and this revision. Body meshes shared by multiple clothing fit bindings therefore reuse one evaluated Morph delta buffer for the same avatar state; changing any body or expression weight invalidates all prior entries without mutating the shared `AvatarAsset`.

The cache stores only Morph deltas, never fitted or skinned positions. `ClothingFitEvaluator` continues to reconstruct garment positions from immutable body bind-space positions plus the current body Morph deltas on each fit request. Garment-local Morph deltas are still applied once after fit, and the garment is independently skinned afterward. Returning Morph weights to their defaults therefore reproduces the original fit rather than accumulating prior refit offsets. Cache lifetime follows the owning `AvatarInstance`, including move operations and destruction. The cache is intended for the instance's serialized evaluation/update path; concurrent mutation and evaluation of one `AvatarInstance` is not a supported thread-safety contract.
