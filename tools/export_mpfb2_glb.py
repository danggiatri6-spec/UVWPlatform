"""Export selected MPFB2 meshes with strict UVW source topology metadata."""
from __future__ import annotations
import argparse
import sys
from pathlib import Path
import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from uvw_glb_metadata import (GlbContractError, inject_per_mesh, inject_morph_metadata, read_glb, get_binary, validate_skin_contract)  # noqa: E402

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

    # Each selected mesh may belong to a different source topology domain.
    # Set all three custom properties on an object to override the CLI defaults:
    # uvw_source_topology, uvw_source_topology_version, uvw_source_vertex_count.
    metadata_by_mesh = {}
    allowed_modifiers = {"ARMATURE", "MASK"}
    for obj in objects:
        mesh = obj.data
        unsupported_modifiers = [f"{m.name} ({m.type})" for m in obj.modifiers
                                 if m.type not in allowed_modifiers]
        if unsupported_modifiers:
            raise GlbContractError(
                f"{obj.name} has modifiers outside the audited MPFB2 allowlist "
                f"{unsupported_modifiers}; bake/re-author source topology before export"
            )

        custom_keys = (
            "uvw_source_topology",
            "uvw_source_topology_version",
            "uvw_source_vertex_count",
        )
        custom_present = [key in obj for key in custom_keys]
        if any(custom_present) and not all(custom_present):
            raise GlbContractError(
                f"{obj.name} must define all three per-object source topology properties"
            )
        if all(custom_present):
            topology_id = str(obj[custom_keys[0]]).strip()
            topology_version = str(obj[custom_keys[1]]).strip()
            source_vertex_count = int(obj[custom_keys[2]])
        else:
            topology_id = args.topology_id
            topology_version = args.topology_version
            source_vertex_count = args.source_vertex_count
        if not topology_id or not topology_version or source_vertex_count <= 0:
            raise GlbContractError(f"{obj.name} has invalid source topology metadata")

        attr = mesh.attributes.get(ATTR)
        if attr is None:
            if len(objects) != 1:
                raise GlbContractError("Multiple mesh objects require pre-authored source-ID attributes")
            if len(mesh.vertices) != source_vertex_count:
                raise GlbContractError(
                    f"{obj.name} has {len(mesh.vertices)} source vertices but "
                    f"its source metadata declares {source_vertex_count}"
                )
            attr = mesh.attributes.new(name=ATTR, type="INT", domain="POINT")
            for vertex in mesh.vertices:
                attr.data[vertex.index].value = vertex.index
        if attr.domain != "POINT" or attr.data_type != "INT" or len(attr.data) != len(mesh.vertices):
            raise GlbContractError(f"{obj.name}.{ATTR} must be POINT-domain INT")
        if len(attr.data) == 0:
            raise GlbContractError(f"{obj.name} has no source IDs")
        for item in attr.data:
            if int(item.value) < 0 or int(item.value) >= source_vertex_count:
                raise GlbContractError(
                    f"{obj.name} has source ID outside its declared source topology"
                )

        contract = {
            "topology_id": topology_id,
            "topology_version": topology_version,
            "source_vertex_count": source_vertex_count,
        }
        for alias in {obj.name, mesh.name}:
            if alias in metadata_by_mesh and metadata_by_mesh[alias] != contract:
                raise GlbContractError(f"Conflicting source topology contracts for mesh alias {alias!r}")
            metadata_by_mesh[alias] = contract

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
    # Never let a failed/cancelled Blender operator pass by observing a stale
    # GLB left by an earlier run at the same destination.
    if output.exists():
        output.unlink()
    bpy.ops.object.select_all(action="DESELECT")
    for obj in sorted(export_objects, key=lambda o: (o.type != "ARMATURE", o.name)):
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    props = set(bpy.ops.export_scene.gltf.get_rna_type().properties.keys())
    required = {"export_attributes", "export_extras", "export_skins", "export_morph", "export_apply", "use_selection"}
    missing = required - props
    if missing:
        raise GlbContractError(
            "Installed glTF exporter lacks required options: " + ", ".join(sorted(missing))
        )
    options = {
        "filepath": str(output), "export_format": "GLB", "use_selection": True,
        "export_extras": True, "export_attributes": True, "export_apply": True,
        "export_skins": True, "export_morph": True,
    }
    result = bpy.ops.export_scene.gltf(**{k: v for k, v in options.items() if k in props})
    if "FINISHED" not in result or not output.exists():
        raise GlbContractError(f"Blender GLB export failed: {result}")
    raw_doc, raw_chunks = read_glb(output)
    skinned_mesh_nodes = validate_skin_contract(raw_doc, get_binary(raw_doc, raw_chunks))
    primitive_count = inject_per_mesh(output, output, metadata_by_mesh)
    import math
    morph_metadata = {}
    for obj in objects:
        keys = obj.data.shape_keys
        if keys is None or len(keys.key_blocks) <= 1: continue
        records = []
        for key in list(keys.key_blocks)[1:]:
            name=key.name.strip()
            if not name: raise GlbContractError(f"{obj.name} has unnamed shape key")
            category=str(key.get("uvw_morph_category","")).strip()
            if not category:
                lower=name.lower()
                category=next((c for p,c in (("body.","Body"),("face.","Face"),("muscle.","Muscle"),("expression.","Expression"),("expr.","Expression")) if lower.startswith(p)),"Custom")
            if category not in {"Body","Face","Expression","Muscle","Custom"}: raise GlbContractError(f"Unsupported morph category: {category}")
            default=float(key.get("uvw_default_weight",key.value)); minimum=float(key.get("uvw_min_weight",key.slider_min)); maximum=float(key.get("uvw_max_weight",key.slider_max))
            if not all(math.isfinite(v) for v in (default,minimum,maximum)) or minimum>default or default>maximum: raise GlbContractError(f"{obj.name}.{name} invalid weight range")
            tags=key.get("uvw_expression_tags",[])
            if not isinstance(tags,(list,tuple)) or any(not isinstance(t,str) or not t for t in tags): raise GlbContractError(f"{obj.name}.{name} invalid expression tags")
            mid=str(key.get("uvw_morph_id",f"{obj.name}::{name}")).strip()
            if not mid: raise GlbContractError(f"{obj.name}.{name} empty morph ID")
            records.append({"name":name,"morphId":mid,"category":category,"defaultWeight":default,"minWeight":minimum,"maxWeight":maximum,"expressionTags":list(tags)})
        morph_metadata[obj.name]=records
        morph_metadata[obj.data.name]=records
    if not morph_metadata:
        raise GlbContractError("MPFB2 body export requires at least one authored semantic Shape Key")
    inject_morph_metadata(output,morph_metadata)
    print(f"UVW_EXPORT_OK objects={len(objects)} skinned_nodes={skinned_mesh_nodes} "
          f"primitives={primitive_count} source_topology_domains={len(objects)} "
          f"default_topology={args.topology_id}@{args.topology_version} "
          f"default_source_vertices={args.source_vertex_count} output={output}")


if __name__ == "__main__":
    main()
