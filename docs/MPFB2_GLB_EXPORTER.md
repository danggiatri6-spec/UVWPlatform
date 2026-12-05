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
the GLB, and repeats validation. Missing or float attributes fail closed.

Run pure-Python tests with:

    python -m unittest discover -s tools -p "test_uvw_glb_metadata.py" -v

These tests do not replace a real Blender export or UVW C++ importer validation.
