# UVW MPFB2 / Blender GLB exporter

Run Blender with an authoritative MPFB2 body mesh selected:

    blender --background body.blend --python tools/export_mpfb2_glb.py -- --output body_uvw.glb --topology-id hm08 --topology-version female-1.0 --source-vertex-count 19158

For one selected mesh without unsupported modifiers, the script initializes
the POINT-domain integer attribute _UVW_SOURCE_VERTEX_ID from the authoritative
pre-modifier mesh vertex indices. Multiple selected objects must carry explicit
source-ID attributes; each object may use the shared body topology namespace or
an independently declared topology domain. The exporter never assumes
independent local indices match.
When IDs are initialized automatically, the selected authoritative mesh vertex
count must exactly equal --source-vertex-count; an existing pre-authored ID map
may represent a surviving subset after the approved MASK modifier.
For a scene containing separate body and clothing topology domains,
author per-object Blender custom properties
`uvw_source_topology`, `uvw_source_topology_version`, and
`uvw_source_vertex_count` on each object whose domain differs from the CLI
defaults. The object must also carry its own POINT-domain `_UVW_SOURCE_VERTEX_ID`
attribute. For example, HeadMat and BodyMat partitions can share the HM08 source
domain, while a dress object uses its own garment topology ID and source count.
The postprocessor writes topology metadata to each glTF mesh and primitive
independently; it does not stamp one global asset-level topology over unrelated
garment and body meshes. All selected objects must resolve to an unambiguous
per-mesh contract.

The initial audited allowlist is intentionally narrow: only ARMATURE and
deletion-only MASK modifiers are accepted. Every other modifier is rejected
until its topology-preservation behavior has been explicitly reviewed and
admitted. The glTF export applies the deletion-only MASK modifier while
excluding ARMATURE from modifier baking, so surviving vertices retain their
authored source IDs and the skin remains active. A mask can remove source
vertices needed by a particular MHCLO triangle; the downstream body-triangle
resolver intentionally rejects such missing references instead of guessing.
This prevents an unreviewed modifier from silently changing source vertex
identity. The exporter also removes any pre-existing destination file before
invoking Blender, so a cancelled export cannot be mistaken for a fresh
successful output.

Blender 4.2's glTF exporter writes POINT/INT custom attributes as FLOAT.
The postprocessor accepts that representation only when every value is finite,
non-negative, exactly integral, and below the declared source vertex count. It
rewrites the actual four-byte payload values to UNSIGNED_INT (5125), updates
accessor metadata, and validates the rewritten GLB. Fractional, non-finite,
out-of-range, sparse, or shared-with-other-semantics source accessors fail
closed; it never changes componentType without converting the underlying bytes.
For the in-place FLOAT conversion, the source accessor must also have a dedicated
bufferView; shared bufferViews are rejected to prevent accidental mutation of
another vertex attribute.

The exporter also includes each selected mesh's referenced Armature modifier
object (and Armature parent), preventing skin and joint data from being silently
omitted when only mesh objects were initially selected. Before writing topology
metadata, it validates that the GLB contains skins, joint nodes, FLOAT MAT4
inverse-bind matrices with matching counts, and JOINTS_0 / WEIGHTS_0 VEC4
attributes matching each skinned primitive's POSITION count. The validator
also reads the binary JOINTS_0 / WEIGHTS_0 payloads, checks joint indices against
the skin's joint table, verifies finite inverse-bind matrices, and rejects
negative, non-finite, zero-total, or materially non-normalized vertex weights.
Every node using a source-topology mesh must reference a skin. A
structurally valid GLB without real skinning is rejected.

The FLOAT-to-UINT32 bridge is deliberately limited to source counts at or below
2^24. Beyond that boundary, IEEE-754 single precision cannot represent every
integer source ID; use an exporter path that writes unsigned integer accessors
directly instead of risking silent ID collisions.

Run pure-Python tests with:

    python -m unittest discover -s tools -p "test_uvw_glb_metadata.py" -v
    python -m unittest discover -s tools -p "test_uvw_source_vertex_map.py" -v

These tests do not replace a real Blender export or UVW C++ importer validation.


## Viewer: load an MHCLO garment with a GLB body

The Windows V0 Viewer now accepts a GLB avatar and an MHCLO garment in one
launch. The garment companion OBJ, MHMAT, and matching MHW sidecars are resolved
relative to the MHCLO file by AvatarAssetBuilder.

    uvw_v0_viewer.exe --glb body_uvw.glb --mhclo better_socks_low.mhclo --rig-type hm08 --body-mesh-index 2 --clothing-item-id better_socks_low --verify-screenshots output/viewer-check

The body and clothing mesh indices are imported AvatarAsset mesh indices,
not glTF primitive indices. Use `--clothing-mesh-index` to bind the MHCLO fit
to a clothing mesh already present in the GLB rather than importing its
companion OBJ again. Both selected meshes must have their own sourceTopology,
sourceTopologyVersion, sourceVertexCount, and sourceMapEntries; use the Viewer
import log to confirm that the body source topology matches the MHCLO basemesh
and that the garment source IDs match the MHCLO companion OBJ's vertex domain.
Missing correspondence on either mesh is rejected; render vertex counts and
mesh order are not accepted as proof of identity. The rig type is passed to the
existing MHW sidecar resolver. If clothing is requested without a base GLB, or without
rig type/body mesh index, the viewer exits with an error rather than silently
ignoring the garment.

The MHMAT loader validates diffuse RGB, metallic, roughness, and opacity
factors as finite values in [0, 1]. Referenced texture files must exist; missing
files fail the garment import instead of producing a silently incomplete
material. Base color, normal, occlusion, and emission maps populate native
material slots. Roughness, metallic, bump, specular, displacement, transparency,
and subsurface map references are retained as MPFB2 material extensions when
the current preview renderer has no matching native slot.

AvatarAssetBuilder now supports cloning an existing validated AvatarAsset,
preserving its skeleton, canonical rig, inverse bind matrices, skinning,
materials, resources, morphs, and metadata before appending clothing. The
existing MpFb2Preview draw path already evaluates ClothingFitBinding entries
through AvatarInstance::evaluateClothingDeformedMesh; the new CLI connects the
real MHCLO file loader to that path. This is an integration entry point, not
visual acceptance: run the viewer and inspect the garment under pose/morph
changes before calling the feature complete. The viewer creates the requested
capture directory and fails early if it cannot open the run log there.

## Shape-key / Morph Target contract

Blender Shape Keys are exported as glTF morph targets and annotated in
`mesh.extras.uvwMorphTargets`, in the exact order of `extras.targetNames`.
Each record contains name, stable morphId, category, default/min/max weight,
and expressionTags. Supported categories are Body, Face, Expression, Muscle,
and Custom. Shape Key custom properties `uvw_morph_id`, `uvw_morph_category`,
`uvw_default_weight`, `uvw_min_weight`, `uvw_max_weight`, and
`uvw_expression_tags` override defaults. Without a category property,
body./face./muscle./expression./expr. prefixes are recognized; otherwise the
morph remains Custom. Stable IDs default to mesh-name plus shape-key name.
The importer restores this metadata to MorphTargetData. Legacy GLBs without
UVW metadata remain importable as Custom morphs.

### Runtime capability behavior

When UVW semantic metadata is present, imported MPFB2 Body/Face/Muscle morphs
activate their corresponding slider capability groups even though the asset
origin remains ImportedExternal. Legacy third-party morphs without the UVW
semantic marker remain in the generic morph panel. This does not reclassify an
external GLB as NativeMakeHuman or grant it native skeleton capabilities.

When a source Shape Key is split into multiple glTF primitives or meshes by
material partitioning, every primitive retains the same `morphId`. The asset
validator permits that ID only when the targets are on distinct meshes, carry
the explicit UVW semantic marker, and agree on category, name, weight range,
default, and expression tags. RuntimeMorphState exposes one slider entry per
shared ID, and RuntimeMorphEvaluator applies its weight to every participating
mesh. This avoids duplicate HeadMat/BodyMat sliders for one body measurement.

For male/female shape keys intended to represent the same creator-facing
slider, author the same `uvw_morph_id` custom property and matching name/category/
default/min/max/expressionTags on both Shape Keys. The body-bundle builder
requires at least one shared slider ID and rejects cross-gender semantic drift.
The default ID includes the mesh name to prevent accidental cross-mesh coupling;
explicit shared IDs are the opt-in mechanism for a gender-neutral slider name.

## Authoring source IDs from an authoritative OBJ

For meshes whose Blender vertex order differs from the original MPFB2 OBJ, use
the Blender authoring helper before running the GLB exporter:

    blender --background body.blend --python tools/author_mpfb2_source_ids.py -- --object Body --source-obj basemesh.obj --topology-id hm08 --topology-version 8.0 --tolerance 0.000001

The helper reads OBJ vertex records in their original file order and writes
their zero-based indices into the Blender POINT-domain INT attribute
`_UVW_SOURCE_VERTEX_ID`. It also writes the three per-object topology custom
properties consumed by `export_mpfb2_glb.py`. Run it separately for each
object/domain (for example, HeadMat and BodyMat can each map to the same
basemesh OBJ and share the same HM08 namespace; a garment maps to its own
companion OBJ and garment topology ID).

Matching is deliberately conservative: by default, Blender mesh-local
coordinates and OBJ coordinates must already be in the same coordinate space.
If the OBJ uses a different axis basis, unit scale, or origin, supply an
explicit row-major affine 4x4 matrix mapping OBJ coordinates into Blender
mesh-local coordinates with `--source-to-mesh` followed by its 16 values.
For example, the matrix is applied to source positions before matching; it
does not modify the Blender object or exported geometry. Do not guess this
matrix: derive it from the actual import/export coordinate convention.

Every target vertex must have exactly one OBJ source vertex within the
configured Euclidean tolerance after the optional transform. A target vertex
may reuse a source ID (for example, duplicated seam vertices), but unmatched
vertices and ambiguous coincident/near-coincident source vertices are rejected.
The helper never falls back to matching by vertex count, current vertex order,
mesh name, or nearest candidate when ambiguous. If the source contains
coincident vertices that cannot be distinguished by coordinates, author the
map from a stronger provenance source instead of increasing tolerance or
guessing.

The helper refuses to overwrite an existing source-ID attribute. Preserve the
attribute through any subsequent topology-preserving edits and bake object
transforms before GLB export as required by the GLB transform contract. After
authoring, inspect the printed source/target counts and run the Python
validator; the real Blender export and Viewer import still require separate
acceptance.

The per-mesh GLB postprocessor also rejects a source accessor reused by two
different topology domains, or reused as a non-source vertex attribute/index
accessor. It revalidates source-ID ranges and metadata after writing the GLB;
metadata round-trip alone is not treated as proof of correspondence.


## Existing-GLB clothing correspondence audit

After binding an MHCLO sidecar to a clothing mesh already exported in the GLB,
use `tools/audit_mpfb2_clothing_binding.py` to compare the selected Viewer mesh
indices with the per-mesh topology metadata, authoritative body/garment OBJ
source counts, and MHCLO basemesh/fit-record declarations. The command and
required evidence are documented in
`docs/MPFB2_BODY_BUNDLE_ACCEPTANCE.md`.

The audit reports the glTF mesh/primitive pair behind each Viewer mesh index
and the primitive material index/name. It rejects body topology mismatches,
body/garment source-count mismatches, garment fit-record-count mismatches,
out-of-domain MHCLO body references, and missing source-ID metadata.

This is deliberately not a coordinate-correspondence proof: a successful
audit does not prove the source-to-Blender transform or the correctness of
each individual source ID. The authoring helper's strict coordinate matching,
real Blender export logs, and Viewer visual acceptance remain required.
