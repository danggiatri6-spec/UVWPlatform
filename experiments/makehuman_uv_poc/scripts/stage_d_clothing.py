import json
import os
import re
import bpy
from mathutils import Vector

from bl_ext.user_default.mpfb.entities.clothes.mhclo import Mhclo
from bl_ext.user_default.mpfb.services.clothesservice import ClothesService
from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")
RENDERS_DIR = os.path.join(OUT_DIR, "renders")
CLOTHES_ROOT = r"K:\makeskinexe\assets\makehuman\packs\makehuman-system-assets\clothes"


def inspect_mhclo(path):
    with open(path, "r", encoding="utf-8", errors="ignore") as f:
        lines = f.readlines()
    verts_section = False
    delete_verts_section = False
    exact_refs = 0
    bary_refs = 0
    delete_tokens = 0
    scale_refs = []
    for raw in lines:
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if line == "verts 0":
            verts_section = True
            delete_verts_section = False
            continue
        if line == "delete_verts":
            delete_verts_section = True
            verts_section = False
            continue
        if line.startswith(("x_scale", "y_scale", "z_scale")):
            scale_refs.append(line)
            continue
        if verts_section:
            parts = line.split()
            if len(parts) == 1:
                exact_refs += 1
            elif len(parts) >= 6:
                bary_refs += 1
        elif delete_verts_section:
            delete_tokens += len(line.split())
    return {
        "exact_vertex_refs": exact_refs,
        "barycentric_3vert_refs": bary_refs,
        "delete_verts_tokens": delete_tokens,
        "scale_anchors": scale_refs,
    }


def setup_camera(cam_loc, look_at):
    scene = bpy.context.scene
    if not scene.camera:
        cam_data = bpy.data.cameras.new("Cam")
        cam_obj = bpy.data.objects.new("Cam", cam_data)
        scene.collection.objects.link(cam_obj)
        scene.camera = cam_obj
    cam = scene.camera
    cam.location = cam_loc
    direction = Vector(look_at) - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    return scene


def count_inside_body_verts(cloth_obj, human_obj):
    """Evaluates deformed meshes and counts garment vertices inside body bounding/ray check."""
    depsgraph = bpy.context.evaluated_depsgraph_get()
    c_eval = cloth_obj.evaluated_get(depsgraph)
    h_eval = human_obj.evaluated_get(depsgraph)
    c_mesh = c_eval.to_mesh()
    h_mesh = h_eval.to_mesh()

    # Build BVHTree on body vertices/polygons
    from mathutils.bvhtree import BVHTree
    bvh = BVHTree.FromObject(human_obj, depsgraph)
    c_mat = cloth_obj.matrix_world
    h_inv = human_obj.matrix_world.inverted()

    inside = 0
    total = len(c_mesh.vertices)
    for v in c_mesh.vertices:
        p_local = h_inv @ (c_mat @ v.co)
        loc, norm, idx, dist = bvh.find_nearest(p_local)
        if loc is not None and dist < 0.02:
            if (p_local - loc).dot(norm) < -0.003:
                inside += 1

    c_eval.to_mesh_clear()
    h_eval.to_mesh_clear()
    return inside, total


def set_pose(rig, pose_dict):
    if not rig or rig.type != "ARMATURE":
        return
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    for pb in rig.pose.bones:
        pb.rotation_mode = "XYZ"
        pb.rotation_euler = (0.0, 0.0, 0.0)
    for bname, rot in pose_dict.items():
        if bname in rig.pose.bones:
            rig.pose.bones[bname].rotation_euler = rot
    bpy.ops.object.mode_set(mode="OBJECT")
    bpy.context.view_layer.update()


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_uv_partitioned.blend"))
    female = bpy.data.objects["MPFB_Female_Base"]
    male = bpy.data.objects["MPFB_Male_Base"]
    f_rig = female.parent
    m_rig = male.parent

    # Move female to origin, male to x=1.2 for clear side-by-side renders
    female.location.x = 0.0
    if f_rig:
        f_rig.location.x = 0.0
    male.location.x = 1.2
    if m_rig:
        m_rig.location.x = 1.2

    garments = [
        ("female_casualsuit01", female, os.path.join(CLOTHES_ROOT, "female_casualsuit01", "female_casualsuit01.mhclo")),
        ("female_elegantsuit01", female, os.path.join(CLOTHES_ROOT, "female_elegantsuit01", "female_elegantsuit01.mhclo")),
        ("male_worksuit01", male, os.path.join(CLOTHES_ROOT, "male_worksuit01", "male_worksuit01.mhclo")),
    ]

    results = {}
    equipped_objs = {}
    for gname, target_human, mhclo_path in garments:
        mhclo_info = inspect_mhclo(mhclo_path)
        cloth_obj = HumanService.add_mhclo_asset(mhclo_path, target_human, asset_type="clothes", subdiv_levels=0)
        cloth_obj.name = f"Cloth_{gname}"
        equipped_objs[gname] = cloth_obj
        inside, total = count_inside_body_verts(cloth_obj, target_human)
        results[gname] = {
            "mhclo_info": mhclo_info,
            "cloth_vert_count": total,
            "cloth_uv_layers": [uv.name for uv in cloth_obj.data.uv_layers],
            "standing_penetration_verts": inside,
            "standing_penetration_pct": round(100.0 * inside / max(total, 1), 2),
        }

    # Hide female_elegantsuit01 so female_casualsuit01 and male_worksuit01 render cleanly side-by-side
    equipped_objs["female_elegantsuit01"].hide_render = True
    equipped_objs["female_elegantsuit01"].hide_viewport = True

    scene = setup_camera((0.6, -2.8, 1.05), (0.6, 0.0, 0.90))
    scene.render.filepath = os.path.join(RENDERS_DIR, "clothing_standing.png")
    bpy.ops.render.render(write_still=True)

    # Test poses on female_casualsuit01 & male_worksuit01:
    # Female: arms raised + crouch; Male: walking stride
    set_pose(f_rig, {
        "upperarm_l": (0.0, 0.0, 1.1),
        "upperarm_r": (0.0, 0.0, -1.1),
        "thigh_l": (-0.65, 0.0, 0.0),
        "calf_l": (1.15, 0.0, 0.0),
        "thigh_r": (-0.65, 0.0, 0.0),
        "calf_r": (1.15, 0.0, 0.0),
    })
    set_pose(m_rig, {
        "thigh_l": (-0.45, 0.0, 0.0),
        "calf_l": (0.35, 0.0, 0.0),
        "thigh_r": (0.35, 0.0, 0.0),
        "upperarm_l": (0.35, 0.0, 0.0),
        "upperarm_r": (-0.35, 0.0, 0.0),
    })
    inside_f_pose, tot_f = count_inside_body_verts(equipped_objs["female_casualsuit01"], female)
    inside_m_pose, tot_m = count_inside_body_verts(equipped_objs["male_worksuit01"], male)
    results["female_casualsuit01"]["arms_up_crouch_penetration_verts"] = inside_f_pose
    results["female_casualsuit01"]["arms_up_crouch_penetration_pct"] = round(100.0 * inside_f_pose / max(tot_f, 1), 2)
    results["male_worksuit01"]["walk_penetration_verts"] = inside_m_pose
    results["male_worksuit01"]["walk_penetration_pct"] = round(100.0 * inside_m_pose / max(tot_m, 1), 2)

    scene.render.filepath = os.path.join(RENDERS_DIR, "clothing_arms_up_crouch.png")
    bpy.ops.render.render(write_still=True)

    # Reset poses and test Morph (body width / chest / waist / hip macrodetails + refit)
    set_pose(f_rig, {})
    set_pose(m_rig, {})
    macro_f = TargetService.get_default_macro_info_dict()
    macro_f["gender"] = 0.0
    macro_f["weight"] = 0.85
    macro_f["proportions"] = 0.85
    macro_f["cupsize"] = 0.85
    TargetService.reapply_macro_details(female, macro_f)
    for gname, ghuman, gpath in garments:
        if ghuman == female:
            mh = Mhclo()
            mh.load(gpath)
            mh.clothes = equipped_objs[gname]
            ClothesService.fit_clothes_to_human(equipped_objs[gname], female, mhclo=mh, set_parent=False)

    macro_m = TargetService.get_default_macro_info_dict()
    macro_m["gender"] = 1.0
    macro_m["weight"] = 0.85
    macro_m["muscle"] = 0.85
    TargetService.reapply_macro_details(male, macro_m)
    for gname, ghuman, gpath in garments:
        if ghuman == male:
            mh = Mhclo()
            mh.load(gpath)
            mh.clothes = equipped_objs[gname]
            ClothesService.fit_clothes_to_human(equipped_objs[gname], male, mhclo=mh, set_parent=False)

    inside_f_morph, _ = count_inside_body_verts(equipped_objs["female_casualsuit01"], female)
    inside_m_morph, _ = count_inside_body_verts(equipped_objs["male_worksuit01"], male)
    results["female_casualsuit01"]["morph_refit_penetration_verts"] = inside_f_morph
    results["female_casualsuit01"]["morph_refit_penetration_pct"] = round(100.0 * inside_f_morph / max(tot_f, 1), 2)
    results["male_worksuit01"]["morph_refit_penetration_verts"] = inside_m_morph
    results["male_worksuit01"]["morph_refit_penetration_pct"] = round(100.0 * inside_m_morph / max(tot_m, 1), 2)

    scene.render.filepath = os.path.join(RENDERS_DIR, "clothing_morph_refit.png")
    bpy.ops.render.render(write_still=True)

    # Verify base human UV layers & vertex count remained untouched!
    results["base_female_vert_count_after_clothing"] = len(female.data.vertices)
    results["base_female_uv_layers_after_clothing"] = [uv.name for uv in female.data.uv_layers]

    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_clothed_for_glb.blend"))
    with open(os.path.join(OUT_DIR, "stage_d_clothing.json"), "w", encoding="utf-8") as f:
        json.dump(results, f, indent=2)
    print("STAGE_D_OK")


if __name__ == "__main__":
    main()
