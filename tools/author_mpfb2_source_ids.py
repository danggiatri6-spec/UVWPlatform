"""Author source IDs on one Blender mesh from an authoritative OBJ."""
from __future__ import annotations
import argparse
import sys
from pathlib import Path
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from uvw_source_vertex_map import (  # noqa: E402
    SourceVertexMapError, build_source_vertex_map, read_obj_positions,
    transform_source_positions,
)

ATTRIBUTE = "_UVW_SOURCE_VERTEX_ID"

def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--object", required=True, help="Blender mesh object name")
    parser.add_argument("--source-obj", required=True, help="Authoritative OBJ vertex source")
    parser.add_argument("--topology-id", required=True)
    parser.add_argument("--topology-version", required=True)
    parser.add_argument("--tolerance", type=float, default=1e-6)
    parser.add_argument("--source-to-mesh", type=float, nargs=16, metavar=("M00","M01","M02","M03","M10","M11","M12","M13","M20","M21","M22","M23","M30","M31","M32","M33"), help="Optional row-major affine 4x4 matrix mapping OBJ coordinates into Blender mesh-local coordinates")
    args = parser.parse_args(argv)

    obj = bpy.data.objects.get(args.object)
    if obj is None or obj.type != "MESH":
        raise SourceVertexMapError(f"Blender mesh object not found: {args.object!r}")
    if ATTRIBUTE in obj.data.attributes:
        raise SourceVertexMapError(
            f"{obj.name} already has {ATTRIBUTE}; refusing to overwrite authored identity"
        )
    topology_keys = (
        "uvw_source_topology",
        "uvw_source_topology_version",
        "uvw_source_vertex_count",
    )
    existing_topology = [key for key in topology_keys if key in obj]
    if existing_topology:
        raise SourceVertexMapError(
            f"{obj.name} already has source topology properties {existing_topology}; "
            "refusing to replace an existing source contract"
        )
    topology_id = args.topology_id.strip()
    topology_version = args.topology_version.strip()
    if not topology_id or not topology_version:
        raise SourceVertexMapError("Topology ID and version must be non-empty")

    source_positions = read_obj_positions(args.source_obj)
    if args.source_to_mesh is not None:
        source_positions = transform_source_positions(source_positions, args.source_to_mesh)
    if len(source_positions) > 0x7FFFFFFF:
        raise SourceVertexMapError("Blender POINT-domain INT cannot represent this source vertex count")
    target_positions = [tuple(vertex.co) for vertex in obj.data.vertices]
    source_ids = build_source_vertex_map(source_positions, target_positions, tolerance=args.tolerance)
    attribute = obj.data.attributes.new(name=ATTRIBUTE, type="INT", domain="POINT")
    for vertex_index, source_id in enumerate(source_ids):
        attribute.data[vertex_index].value = source_id

    obj["uvw_source_topology"] = topology_id
    obj["uvw_source_topology_version"] = topology_version
    obj["uvw_source_vertex_count"] = len(source_positions)
    print(
        f"UVW_SOURCE_IDS_OK object={obj.name} target_vertices={len(source_ids)} "
        f"source_vertices={len(source_positions)} topology={topology_id}@{topology_version}"
    )

if __name__ == "__main__":
    main()
