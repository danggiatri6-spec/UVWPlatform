# MPFB2 GLB source-topology metadata contract

## Purpose

UVW stores imported geometry in primitive-local vertex order. glTF exporters may duplicate one source vertex when splitting UV seams, normal seams, material boundaries, or primitives. A clothing fit authored against MakeHuman's source mesh must therefore not assume that imported vertex index equals the original MakeHuman vertex index.

The following metadata is the explicit correspondence contract used by UVW. It is import metadata, not a replacement for glTF's own POSITION/index topology and not UVW's runtime topology fingerprint.

## Required fields

### Primitive vertex attribute

Each primitive that must participate in source-topology clothing fitting should export:

- Attribute semantic: **_UVW_SOURCE_VERTEX_ID**
- Accessor type: **SCALAR**
- Component type: **UNSIGNED_BYTE (5121)**, **UNSIGNED_SHORT (5123)**, or **UNSIGNED_INT (5125)**
- normalized: omitted or false
- count: exactly equal to that primitive's POSITION accessor count
- Each value: zero-based vertex index in the original, unsplit source topology

The attribute is primitive-local and follows exactly the same vertex order as POSITION. If a source vertex is duplicated for a UV/normal seam, every duplicate carries the same source ID. Values are not required to be unique or contiguous within a primitive.

### Metadata

Write the following fields in asset.extras, mesh.extras, or primitive.extras:

    {
      "uvwSourceTopology": "hm08",
      "uvwSourceTopologyVersion": "1.0",
      "uvwSourceVertexCount": 19158
    }

- uvwSourceTopology: stable source topology family identifier. For MakeHuman HM08, use hm08.
- uvwSourceTopologyVersion: producer/source topology revision, stored separately from the topology family identifier.
- uvwSourceVertexCount: exact number of vertices in the original unsplit source topology, not the number of vertices in the exported primitive.

More-specific metadata overrides less-specific metadata in this order: primitive extras, mesh extras, asset extras. Exporters should write consistent values at all levels they use. Do not write UVW's nativeManifest.topologyStandard into uvwSourceTopology; the source ID and UVW runtime standard are separate namespaces.

## Split meshes and material partitions

When HeadMat and BodyMat are exported as separate meshes/primitives, each primitive must carry its own _UVW_SOURCE_VERTEX_ID values. IDs continue to refer to the same original source topology index space. Do not renumber IDs from zero per material partition.

If Blender/MPFB2 creates multiple primitive vertices from one source vertex, copy the source ID to every duplicate. The attribute must be generated from the source mesh vertex identity before any exporter-side vertex splitting; it must not be reconstructed from position, UV coordinates, or nearest-neighbor matching.

## MHCLO clothing OBJ vertex order

MakeHuman MHCLO vertex-fit records are consumed in the companion clothing OBJ's original source-vertex order. OBJ import may expand that source vertex into multiple UV/normal seam vertices. UVW records both the raw OBJ source vertex count and, for every imported clothing vertex, its original OBJ v index. The importer requires the MHCLO record count to equal the exact source vertex count, then expands each record by the imported clothing mesh's source ID. The real validation fixture measured 488 raw OBJ vertices, 572 imported render vertices, and 488 MHCLO fit records. The 84 additional render vertices are seam duplicates. No positional matching or vertex-order guessing is used.

For body fitting, the MHCLO basemesh identifier must match the body's explicit sourceTopologyId. A body source map also requires an exact sourceVertexCount. A weighted three-vertex MHCLO reference must match exactly one actual triangle in the imported body primitive; disconnected vertices, missing source IDs, or ambiguous duplicate triangles are rejected.

## UVW import behavior

UVW validates accessor type, component type, normalization state, and count against POSITION. It preserves duplicate source IDs. MHCLO fitting uses the source IDs to map source references to imported body vertices and requires all three weighted references to resolve to one actual body triangle. Ambiguous or missing mappings fail closed.

If the attribute is absent, UVW does not infer correspondence from vertex counts, mesh order, or spatial proximity. A body that declares a source topology but omits the correspondence cannot be used for source-indexed MHCLO fitting.

## Exporter implementation note

The repository now includes tools/export_mpfb2_glb.py and tools/uvw_glb_metadata.py. The Blender script initializes a POINT-domain integer source-ID attribute from mesh vertex indices only for a single authoritative mesh without topology-changing modifiers. Multiple selected objects must already carry a shared source-ID namespace. After export, the GLB postprocessor validates every primitive attribute against POSITION, checks unsigned component type, normalization, count, and source-ID range, then injects the three metadata values into asset, mesh, and primitive extras. It reopens and validates the rewritten GLB before reporting success. A real production MPFB2 export and UVW importer round-trip are still required; pure Python tests do not prove Blender exporter compatibility.


### Existing GLB clothing binding preflight

The Viewer path that binds an MHCLO sidecar to meshes already present in a GLB
requires exact source correspondence on **both** selected meshes:

- Body mesh: source topology ID/version, exact source vertex count, and one
  `_UVW_SOURCE_VERTEX_ID` for every imported render vertex.
- Clothing mesh: the same metadata shape, with IDs referring to the MHCLO
  companion OBJ's source clothing vertex domain.

The body map resolves MHCLO's body triangle and delete-vertex references. The
clothing map expands source-ordered MHCLO fit records onto render vertices
created by UV/normal seam splitting. A matching render-vertex count or an
assumed exporter ordering is not sufficient. Missing metadata is rejected
before sidecar loading or appearance mutation. The lower-level importer retains
its identity-index path for explicitly constructed in-memory assets and legacy
tests; the GLB file-binding entry point does not use that fallback.

## Signed MHCLO skinning weights

MHCLO barycentric coordinates may be signed because they can extrapolate beyond a source triangle. Interpolating the source vertices' joint weights with those coordinates is an affine operation; the resulting per-joint coefficients can also be negative or exceed 1 while their algebraic sum remains 1.

UVW marks only these derived clothing SkinningData records with allowSignedWeights. The CPU RuntimeMeshDeformer applies the signed coefficients without clamping and normalizes by their algebraic sum. Ordinary imported skinning remains subject to the default non-negative [0, 1] weight policy. Renderer backends that consume allowSignedWeights data must preserve signed coefficients and must not clamp them to zero or renormalize only the positive subset.

## glTF mesh-node transform contract

The current `GlbVrmImporter` reads mesh accessor positions and morph deltas as authored in the glTF mesh coordinate space. It does not yet instantiate the glTF scene graph or bake node/world transforms into `MeshData`. To prevent a non-unit object scale or translation from being silently discarded, import preflight now rejects:

- any non-identity TRS or `matrix` transform on a node that references a mesh;
- any non-identity transform on an ancestor of such a mesh node;
- a source mesh referenced by more than one node, because the current AvatarAsset importer emits one UVW mesh per source primitive and does not represent multiple scene instances.

The importer accepts identity mesh-node transforms. Exporters must bake object transforms into geometry before producing the GLB. Joint-local transforms remain a separate skeleton concern and are not treated as mesh-node transforms.

This is deliberately fail-closed. Correct future support must apply world transforms consistently to base positions, normals (inverse-transpose), tangents, Morph Target deltas, skin bind data and the mesh/skeleton relationship; applying scale to positions alone would corrupt skinning and morph semantics. This contract does not claim full support for arbitrary glTF scene instancing.
