import json
import os
import struct
import bpy

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")
GLB_DIR = os.path.join(OUT_DIR, "glb")
os.makedirs(GLB_DIR, exist_ok=True)


def parse_glb_json(glb_path):
    with open(glb_path, "rb") as f:
        magic, version, length = struct.unpack("<III", f.read(12))
        assert magic == 0x46546C67 and version == 2
        chunk_len, chunk_type = struct.unpack("<II", f.read(8))
        assert chunk_type == 0x4E4F534A
        return json.loads(f.read(chunk_len).decode("utf-8")), length


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_clothed_for_glb.blend"))

    # Select female rig + female mesh + female_casualsuit01 for clean single-avatar GLB export
    bpy.ops.object.select_all(action="DESELECT")
    female = bpy.data.objects["MPFB_Female_Base"]
    f_rig = female.parent
    cloth = bpy.data.objects["Cloth_female_casualsuit01"]

    # Ensure female mesh has at least one Shape Key (Morph Target) to verify Shape Key export
    if not female.data.shape_keys:
        female.shape_key_add(name="Basis", from_mix=False)
        sk = female.shape_key_add(name="UVW_MorphTest", from_mix=False)
        for v in sk.data:
            v.co.y += 0.01

    female.select_set(True)
    cloth.select_set(True)
    if f_rig:
        f_rig.select_set(True)

    glb_path = os.path.join(GLB_DIR, "uvw_female_uv_partitioned.glb")
    bpy.ops.export_scene.gltf(
        filepath=glb_path,
        export_format="GLB",
        use_selection=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_attributes=True,
        export_skins=True,
        export_morph=True,
        export_morph_normal=True,
        export_apply=False,
    )

    gltf_json, glb_size = parse_glb_json(glb_path)

    # Round-trip re-import into an empty Blender scene to verify Blender <-> GLB consistency
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=glb_path)

    reimported_meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    reimported_arms = [o for o in bpy.data.objects if o.type == "ARMATURE"]

    mesh_summaries = []
    for o in reimported_meshes:
        m = o.data
        mesh_summaries.append({
            "name": o.name,
            "vert_count": len(m.vertices),
            "poly_count": len(m.polygons),
            "uv_layers": [uv.name for uv in m.uv_layers],
            "materials": [mat.name if mat else None for mat in m.materials],
            "shape_key_count": len(m.shape_keys.key_blocks) if m.shape_keys else 0,
            "vertex_group_count": len(o.vertex_groups),
        })

    gltf_mesh_attrs = []
    for m in gltf_json.get("meshes", []):
        prims = []
        for p in m.get("primitives", []):
            prims.append({
                "attributes": sorted(list(p.get("attributes", {}).keys())),
                "targets_count": len(p.get("targets", [])),
                "material": p.get("material"),
            })
        gltf_mesh_attrs.append({"name": m.get("name"), "primitives": prims})

    summary = {
        "glb_path": glb_path,
        "glb_size_bytes": glb_size,
        "gltf_nodes_count": len(gltf_json.get("nodes", [])),
        "gltf_skins_count": len(gltf_json.get("skins", [])),
        "gltf_materials": [m.get("name") for m in gltf_json.get("materials", [])],
        "gltf_images_count": len(gltf_json.get("images", [])),
        "gltf_textures_count": len(gltf_json.get("textures", [])),
        "gltf_meshes": gltf_mesh_attrs,
        "reimported_armatures": [
            {"name": a.name, "bone_count": len(a.data.bones)} for a in reimported_arms
        ],
        "reimported_meshes": mesh_summaries,
    }
    with open(os.path.join(OUT_DIR, "stage_f_glb.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=2)
    print("STAGE_F_OK")


if __name__ == "__main__":
    main()
