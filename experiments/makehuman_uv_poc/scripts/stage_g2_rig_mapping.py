import json
import os
import bpy

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "base_male_female.blend"))
    female = bpy.data.objects["MPFB_Female_Base"]
    rig = female.parent
    mesh = female.data

    # Count vertices with nonzero weight per vertex group
    vg_counts = {vg.name: 0 for vg in female.vertex_groups}
    vg_names = [vg.name for vg in female.vertex_groups]
    for v in mesh.vertices:
        for g in v.groups:
            if g.weight > 1e-6:
                vg_counts[vg_names[g.group]] += 1

    bones = []
    for idx, b in enumerate(rig.data.bones):
        parent_name = b.parent.name if b.parent else None
        # Local rest transform relative to parent bone (or armature origin for root)
        if b.parent:
            local_mat = b.parent.matrix_local.inverted() @ b.matrix_local
        else:
            local_mat = b.matrix_local
        loc = local_mat.to_translation()
        rot = local_mat.to_quaternion()
        # Bone axis in bone-local space is +Y in Blender; in armature space it's (tail - head).normalized()
        axis_arm = (b.tail_local - b.head_local)
        seg_len = axis_arm.length
        axis_dir = axis_arm.normalized() if seg_len > 1e-6 else (0.0, 1.0, 0.0)
        bones.append({
            "index": idx,
            "name": b.name,
            "parent": parent_name,
            "rest_local_translation": [round(loc.x, 5), round(loc.y, 5), round(loc.z, 5)],
            "rest_local_rotation_wxyz": [round(rot.w, 5), round(rot.x, 5), round(rot.y, 5), round(rot.z, 5)],
            "bone_axis_armature": [round(axis_dir[0], 4), round(axis_dir[1], 4), round(axis_dir[2], 4)],
            "segment_length_m": round(seg_len, 5),
            "weighted_vertex_count": vg_counts.get(b.name, 0),
        })

    with open(os.path.join(OUT_DIR, "stage_g2_mpfb_53bones.json"), "w", encoding="utf-8") as f:
        json.dump({"rig_name": rig.name, "bone_count": len(bones), "bones": bones}, f, indent=2)
    print("STAGE_G2_EXTRACT_OK", len(bones))


if __name__ == "__main__":
    main()
