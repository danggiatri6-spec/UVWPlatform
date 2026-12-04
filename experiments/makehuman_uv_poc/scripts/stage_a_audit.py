import json
import os
import bpy
from bpy_extras.mesh_utils import mesh_linked_uv_islands

from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def analyze_human(name, gender_value):
    human = HumanService.create_human()
    human.name = name

    macro = TargetService.get_default_macro_info_dict()
    macro["gender"] = gender_value
    TargetService.reapply_macro_details(human, macro)

    rig = HumanService.add_builtin_rig(human, "game_engine", import_weights=True)

    mesh = human.data
    uv_layers = [uv.name for uv in mesh.uv_layers]
    materials = [m.name if m else None for m in mesh.materials]

    quad_count = sum(1 for p in mesh.polygons if len(p.vertices) == 4)
    tri_count = sum(1 for p in mesh.polygons if len(p.vertices) == 3)
    ngon_count = sum(1 for p in mesh.polygons if len(p.vertices) > 4)

    body_vg = human.vertex_groups.get("body")
    body_vg_idx = body_vg.index if body_vg else -1
    body_verts = set()
    if body_vg_idx >= 0:
        for v in mesh.vertices:
            if any(g.group == body_vg_idx for g in v.groups):
                body_verts.add(v.index)

    body_polys = set()
    for p in mesh.polygons:
        if all(vi in body_verts for vi in p.vertices):
            body_polys.add(p.index)

    uv_layer = mesh.uv_layers[0].data
    all_islands = mesh_linked_uv_islands(mesh)
    body_islands_info = []
    helper_island_count = 0
    for idx, poly_indices in enumerate(all_islands):
        is_body = any(pi in body_polys for pi in poly_indices)
        if not is_body:
            helper_island_count += 1
            continue
        u_min, v_min = 1e9, 1e9
        u_max, v_max = -1e9, -1e9
        vert_set = set()
        for p_idx in poly_indices:
            poly = mesh.polygons[p_idx]
            for l_idx in poly.loop_indices:
                u, v = uv_layer[l_idx].uv
                u_min = min(u_min, u)
                v_min = min(v_min, v)
                u_max = max(u_max, u)
                v_max = max(v_max, v)
            for v_idx in poly.vertices:
                vert_set.add(v_idx)
        body_islands_info.append({
            "island_index": idx,
            "poly_count": len(poly_indices),
            "vert_count": len(vert_set),
            "u_range": [round(u_min, 4), round(u_max, 4)],
            "v_range": [round(v_min, 4), round(v_max, 4)],
        })

    z_vals = [mesh.vertices[vi].co.z for vi in body_verts] if body_verts else [v.co.z for v in mesh.vertices]
    z_min, z_max = min(z_vals), max(z_vals)
    height = z_max - z_min

    vert_uvs = {}
    for p_idx in body_polys:
        poly = mesh.polygons[p_idx]
        for l_idx in poly.loop_indices:
            v_idx = mesh.loops[l_idx].vertex_index
            u, v = uv_layer[l_idx].uv
            vert_uvs.setdefault(v_idx, []).append((u, v))

    def region_stats(filter_fn):
        v_indices = [vi for vi in sorted(body_verts) if filter_fn(mesh.vertices[vi])]
        if not v_indices:
            return {"vert_count": 0}
        us, vs = [], []
        for vi in v_indices:
            for u, v in vert_uvs.get(vi, []):
                us.append(u)
                vs.append(v)
        return {
            "vert_count": len(v_indices),
            "sample_vert_indices": v_indices[:5],
            "u_range": [round(min(us), 4), round(max(us), 4)] if us else None,
            "v_range": [round(min(vs), 4), round(max(vs), 4)] if vs else None,
        }

    regions = {
        "Head": region_stats(lambda v: (v.co.z - z_min) / height >= 0.87),
        "Neck": region_stats(lambda v: 0.82 <= (v.co.z - z_min) / height < 0.87 and abs(v.co.x) < 0.14),
        "Torso": region_stats(lambda v: 0.50 <= (v.co.z - z_min) / height < 0.82 and abs(v.co.x) < 0.22),
        "Arms": region_stats(lambda v: 0.45 <= (v.co.z - z_min) / height < 0.86 and 0.22 <= abs(v.co.x) < 0.50),
        "Hands": region_stats(lambda v: abs(v.co.x) >= 0.50),
        "Legs": region_stats(lambda v: 0.06 <= (v.co.z - z_min) / height < 0.50),
        "Feet": region_stats(lambda v: (v.co.z - z_min) / height < 0.06),
    }

    return {
        "name": name,
        "gender_macro": gender_value,
        "total_vert_count": len(mesh.vertices),
        "total_edge_count": len(mesh.edges),
        "total_poly_count": len(mesh.polygons),
        "quad_count": quad_count,
        "tri_count": tri_count,
        "ngon_count": ngon_count,
        "body_vert_count": len(body_verts),
        "body_poly_count": len(body_polys),
        "body_height_m": round(height, 4),
        "body_z_bounds": [round(z_min, 4), round(z_max, 4)],
        "uv_layers": uv_layers,
        "material_slots": materials,
        "vertex_group_count": len(human.vertex_groups),
        "total_uv_island_count": len(all_islands),
        "helper_uv_island_count": helper_island_count,
        "body_uv_island_count": len(body_islands_info),
        "body_uv_islands": body_islands_info,
        "regions": regions,
        "rig_name": rig.name if rig else None,
        "rig_bone_count": len(rig.data.bones) if rig else 0,
    }, human, rig


def main():
    reset_scene()
    female_info, female_obj, female_rig = analyze_human("MPFB_Female_Base", 0.0)
    female_obj.location.x = -0.8
    if female_rig:
        female_rig.location.x = -0.8

    male_info, male_obj, male_rig = analyze_human("MPFB_Male_Base", 1.0)
    male_obj.location.x = 0.8
    if male_rig:
        male_rig.location.x = 0.8

    blend_path = os.path.join(ASSETS_DIR, "base_male_female.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)

    audit = {
        "blender_version": bpy.app.version_string,
        "female": female_info,
        "male": male_info,
    }
    json_path = os.path.join(OUT_DIR, "stage_a_audit.json")
    with open(json_path, "w", encoding="utf-8") as f:
        json.dump(audit, f, indent=2)
    print("STAGE_A_AUDIT_OK", json_path)


if __name__ == "__main__":
    main()
