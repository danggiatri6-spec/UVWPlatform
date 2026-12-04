import json
import os
import bpy
from mathutils.bvhtree import BVHTree

from bl_ext.user_default.mpfb.entities.clothes.mhclo import Mhclo
from bl_ext.user_default.mpfb.services.clothesservice import ClothesService
from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")
CLOTHES_ROOT = r"K:\makeskinexe\assets\makehuman\packs\makehuman-system-assets\clothes"


def penetration_rate(cloth_obj, human_obj):
    depsgraph = bpy.context.evaluated_depsgraph_get()
    c_eval = cloth_obj.evaluated_get(depsgraph)
    c_mesh = c_eval.to_mesh()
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
    pct = round(100.0 * inside / max(total, 1), 2)
    return inside, total, pct


def set_pose(rig, pose_dict):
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

    female_items = [
        ("female_casualsuit01", "female_casualsuit01/female_casualsuit01.mhclo"),
        ("female_casualsuit02", "female_casualsuit02/female_casualsuit02.mhclo"),
        ("female_elegantsuit01", "female_elegantsuit01/female_elegantsuit01.mhclo"),
        ("female_sportsuit01", "female_sportsuit01/female_sportsuit01.mhclo"),
    ]
    male_items = [
        ("male_casualsuit01", "male_casualsuit01/male_casualsuit01.mhclo"),
        ("male_worksuit01", "male_worksuit01/male_worksuit01.mhclo"),
    ]

    poses = {
        "standing": {},
        "walking": {"thigh_l": (-0.45, 0, 0), "calf_l": (0.35, 0, 0), "thigh_r": (0.35, 0, 0)},
        "running": {"thigh_l": (-0.85, 0, 0), "calf_l": (1.10, 0, 0), "thigh_r": (0.55, 0, 0), "calf_r": (0.65, 0, 0)},
        "arms_up": {"upperarm_l": (0, 0, 1.25), "upperarm_r": (0, 0, -1.25)},
        "crouch": {"thigh_l": (-0.95, 0, 0), "calf_l": (1.45, 0, 0), "thigh_r": (-0.95, 0, 0), "calf_r": (1.45, 0, 0)},
        "sitting": {"thigh_l": (-1.50, 0, 0), "calf_l": (1.50, 0, 0), "thigh_r": (-1.50, 0, 0), "calf_r": (1.50, 0, 0)},
    }

    report = {}

    for name, rel in female_items:
        path = os.path.join(CLOTHES_ROOT, rel)
        cloth = HumanService.add_mhclo_asset(path, female, asset_type="clothes", subdiv_levels=0)
        entry = {"rig_target": "female", "poses": {}}
        for p_name, p_dict in poses.items():
            set_pose(f_rig, p_dict)
            inside, tot, pct = penetration_rate(cloth, female)
            entry["poses"][p_name] = {"inside": inside, "total": tot, "pct": pct}
        set_pose(f_rig, {})
        macro = TargetService.get_default_macro_info_dict()
        macro["gender"] = 0.0
        macro["weight"] = 1.0
        macro["cupsize"] = 1.0
        macro["muscle"] = 1.0
        TargetService.reapply_macro_details(female, macro)
        mh = Mhclo()
        mh.load(path)
        mh.clothes = cloth
        ClothesService.fit_clothes_to_human(cloth, female, mhclo=mh, set_parent=False)
        inside, tot, pct = penetration_rate(cloth, female)
        entry["extreme_morph_refit"] = {"inside": inside, "total": tot, "pct": pct}
        # Reset female macro & remove cloth for clean next test
        macro_reset = TargetService.get_default_macro_info_dict()
        macro_reset["gender"] = 0.0
        TargetService.reapply_macro_details(female, macro_reset)
        bpy.data.objects.remove(cloth, do_unlink=True)
        report[name] = entry

    for name, rel in male_items:
        path = os.path.join(CLOTHES_ROOT, rel)
        cloth = HumanService.add_mhclo_asset(path, male, asset_type="clothes", subdiv_levels=0)
        entry = {"rig_target": "male", "poses": {}}
        for p_name, p_dict in poses.items():
            set_pose(m_rig, p_dict)
            inside, tot, pct = penetration_rate(cloth, male)
            entry["poses"][p_name] = {"inside": inside, "total": tot, "pct": pct}
        set_pose(m_rig, {})
        macro = TargetService.get_default_macro_info_dict()
        macro["gender"] = 1.0
        macro["weight"] = 1.0
        macro["muscle"] = 1.0
        TargetService.reapply_macro_details(male, macro)
        mh = Mhclo()
        mh.load(path)
        mh.clothes = cloth
        ClothesService.fit_clothes_to_human(cloth, male, mhclo=mh, set_parent=False)
        inside, tot, pct = penetration_rate(cloth, male)
        entry["extreme_morph_refit"] = {"inside": inside, "total": tot, "pct": pct}
        macro_reset = TargetService.get_default_macro_info_dict()
        macro_reset["gender"] = 1.0
        TargetService.reapply_macro_details(male, macro_reset)
        bpy.data.objects.remove(cloth, do_unlink=True)
        report[name] = entry

    with open(os.path.join(OUT_DIR, "stage_g5_clothing_expanded.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
    print("STAGE_G5_OK", len(report))


if __name__ == "__main__":
    main()
