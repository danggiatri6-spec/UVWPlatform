"""Export selected MPFB2 meshes with strict UVW source topology metadata."""
from __future__ import annotations
import argparse
import sys
from pathlib import Path
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from uvw_glb_metadata import GlbContractError, inject, read_glb, get_binary, validate_skin_contract  # noqa: E402

ATTR = "_UVW_SOURCE_VERTEX_ID"


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True)
    parser.add_argument("--topology-id", required=True)
    parser.add_argument("--topology-version", required=True)
    parser.add_argument("--source-vertex-count", required=True, type=int)
    args = parser.parse_args(argv)

    objects = sorted((o for o in bpy.context.selected_objects if o.type == "MESH"), key=lambda o: o.name)
    if not objects:
        raise GlbContractError("Select one or more authoritative mesh objects")
    if len(objects) > 1 and any(ATTR not in o.data.attributes for o in objects):
        raise GlbContractError("Multiple mesh objects require pre-authored shared source-ID attributes")

    topology_changing_modifiers = {
        "NODES", "REMESH", "DECIMATE", "BOOLEAN", "SUBSURF", "MULTIRES",
        "SKIN", "BUILD", "WELD", "ARRAY", "MIRROR", "SOLIDIFY",
        "EDGE_SPLIT", "SCREW", "WIREFRAME",
    }
    for obj in objects:
        mesh = obj.data
        topology_modifiers = [m.name for m in obj.modifiers
                              if m.type in topology_changing_modifiers]
        if topology_modifiers:
            raise GlbContractError(
                f"{obj.name} has topology-changing modifiers {topology_modifiers}; "
                "apply them in a dedicated source-topology authoring step before export"
            )
        attr = mesh.attributes.get(ATTR)
        if attr is None:
            attr = mesh.attributes.new(name=ATTR, type="INT", domain="POINT")
            for vertex in mesh.vertices:
                attr.data[vertex.index].value = vertex.index
        if attr.domain != "POINT" or attr.data_type != "INT" or len(attr.data) != len(mesh.vertices):
            raise GlbContractError(f"{obj.name}.{ATTR} must be POINT-domain INT")
        if len(attr.data) == 0:
            raise GlbContractError(f"{obj.name} has no source IDs")
        for item in attr.data:
            if int(item.value) < 0 or int(item.value) >= args.source_vertex_count:
                raise GlbContractError(f"{obj.name} has source ID outside declared source topology")

    # Export the skinning armatures referenced by the selected meshes as well.
    # Selecting only meshes silently strips the glTF skin/joint hierarchy.
    export_objects = set(objects)
    for obj in objects:
        for modifier in obj.modifiers:
            if modifier.type == "ARMATURE" and modifier.object is not None:
                if modifier.object.type != "ARMATURE":
                    raise GlbContractError(
                        f"{obj.name} ARMATURE modifier references a non-armature object"
                    )
                export_objects.add(modifier.object)
        parent = obj.parent
        if parent is not None and parent.type == "ARMATURE":
            export_objects.add(parent)

    output = Path(args.output).expanduser().resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in sorted(export_objects, key=lambda o: (o.type != "ARMATURE", o.name)):
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    props = set(bpy.ops.export_scene.gltf.get_rna_type().properties.keys())
    required = {"export_attributes", "export_extras", "export_skins", "export_apply", "use_selection"}
    missing = required - props
    if missing:
        raise GlbContractError(
            "Installed glTF exporter lacks required options: " + ", ".join(sorted(missing))
        )
    options = {
        "filepath": str(output), "export_format": "GLB", "use_selection": True,
        "export_extras": True, "export_attributes": True, "export_apply": False,
        "export_skins": True,
    }
    result = bpy.ops.export_scene.gltf(**{k: v for k, v in options.items() if k in props})
    if "FINISHED" not in result or not output.exists():
        raise GlbContractError(f"Blender GLB export failed: {result}")
    raw_doc, raw_chunks = read_glb(output)
    skinned_mesh_nodes = validate_skin_contract(raw_doc, get_binary(raw_doc, raw_chunks))
    primitive_count = inject(output, output, args.topology_id, args.topology_version,
                             args.source_vertex_count)
    print(f"UVW_EXPORT_OK objects={len(objects)} skinned_nodes={skinned_mesh_nodes} "
          f"primitives={primitive_count} "
          f"topology={args.topology_id}@{args.topology_version} "
          f"source_vertices={args.source_vertex_count} output={output}")


if __name__ == "__main__":
    main()
