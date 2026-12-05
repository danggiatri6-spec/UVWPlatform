# UVW MPFB2 / Blender GLB exporter

Run Blender with an authoritative MPFB2 body mesh selected:

    blender --background body.blend --python tools/export_mpfb2_glb.py -- --output body_uvw.glb --topology-id hm08 --topology-version 1.0 --source-vertex-count 19158

For one selected mesh without topology-changing modifiers, the script initializes
the POINT-domain integer attribute _UVW_SOURCE_VERTEX_ID from the authoritative
mesh vertex indices. Multiple selected objects must already carry the same
source-ID namespace. The exporter never assumes independent local indices match.

After glTF export, the GLB postprocessor verifies every primitive's source-ID
accessor: SCALAR, unsigned 8/16/32-bit, not normalized, count equal to POSITION,
and all IDs below the declared source vertex count. It then writes topology ID,
version, and exact source count to asset, mesh, and primitive extras, reopens
the GLB, and repeats validation. Missing or unsafe source attributes fail closed.

Run pure-Python tests with:

    python -m unittest discover -s tools -p "test_uvw_glb_metadata.py" -v

These tests do not replace a real Blender export or UVW C++ importer validation.


## Viewer: load an MHCLO garment with a GLB body

The Windows V0 Viewer now accepts a GLB avatar and an MHCLO garment in one
launch. The garment companion OBJ, MHMAT, and matching MHW sidecars are resolved
relative to the MHCLO file by AvatarAssetBuilder.

    uvw_v0_viewer.exe --glb body_uvw.glb --mhclo better_socks_low.mhclo --rig-type hm08 --body-mesh-index 2 --clothing-item-id better_socks_low --verify-screenshots output/viewer-check

The body mesh index is the imported AvatarAsset mesh index, not a glTF primitive
index. Inspect the GLB import log first and select the mesh whose source topology
matches the MHCLO basemesh declaration. The rig type is passed to the existing
MHW sidecar resolver. If clothing is requested without a base GLB, or without
rig type/body mesh index, the viewer exits with an error rather than silently
ignoring the garment.

AvatarAssetBuilder now supports cloning an existing validated AvatarAsset,
preserving its skeleton, canonical rig, inverse bind matrices, skinning,
materials, resources, morphs, and metadata before appending clothing. The
existing MpFb2Preview draw path already evaluates ClothingFitBinding entries
through AvatarInstance::evaluateClothingDeformedMesh; the new CLI connects the
real MHCLO file loader to that path. This is an integration entry point, not
visual acceptance: run the viewer and inspect the garment under pose/morph
changes before calling the feature complete.
