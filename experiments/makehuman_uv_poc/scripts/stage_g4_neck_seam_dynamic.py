import json
import os
import bpy
from mathutils import Vector

from bl_ext.user_default.mpfb.services.targetservice import TargetService

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")
RENDERS_DIR = os.path.join(OUT_DIR, "renders")
TEXTURES_DIR = os.path.join(ASSETS_DIR, "textures")


def make_pbr_mat(name, uv_name, albedo_path, normal_path, rough_path):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    uv = nt.nodes.new("ShaderNodeUVMap")
    uv.uv_map = uv_name

    t_alb = nt.nodes.new("ShaderNodeTexImage")
    t_alb.image = bpy.data.images.load(albedo_path, check_existing=True)
    nt.links.new(uv.outputs["UV"], t_alb.inputs["Vector"])
    nt.links.new(t_alb.outputs["Color"], bsdf.inputs["Base Color"])

    t_rgh = nt.nodes.new("ShaderNodeTexImage")
    t_rgh.image = bpy.data.images.load(rough_path, check_existing=True)
    t_rgh.image.colorspace_settings.name = "Non-Color"
    nt.links.new(uv.outputs["UV"], t_rgh.inputs["Vector"])
    nt.links.new(t_rgh.outputs["Color"], bsdf.inputs["Roughness"])

    t_nrm = nt.nodes.new("ShaderNodeTexImage")
    t_nrm.image = bpy.data.images.load(normal_path, check_existing=True)
    t_nrm.image.colorspace_settings.name = "Non-Color"
    nrm_map = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(uv.outputs["UV"], t_nrm.inputs["Vector"])
    nt.links.new(t_nrm.outputs["Color"], nrm_map.inputs["Color"])
    nt.links.new(nrm_map.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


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
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_dual_mat.blend"))
    female = bpy.data.objects["MPFB_Female_Base"]
    rig = female.parent
    cloth = bpy.data.objects.get("Cloth_female_casualsuit01")
    if cloth:
        cloth.hide_render = True
        cloth.hide_viewport = True

    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.render.resolution_x = 800
    scene.render.resolution_y = 600
    cam = scene.camera
    cam.location = (0.0, -0.62, 1.44)
    cam.rotation_euler = (Vector((0.0, 0.0, 1.38)) - cam.location).to_track_quat("-Z", "Y").to_euler()

    cases = [
        ("g4_neck_head_up.png", {"neck_01": (-0.35, 0.0, 0.0), "head": (-0.25, 0.0, 0.0)}),
        ("g4_neck_head_down.png", {"neck_01": (0.35, 0.0, 0.0), "head": (0.30, 0.0, 0.0)}),
        ("g4_neck_turn_60deg.png", {"neck_01": (0.0, 0.55, 0.0), "head": (0.0, 0.50, 0.0)}),
        ("g4_neck_shoulder_torso_bend.png", {
            "spine_02": (0.20, 0.15, 0.25),
            "clavicle_l": (0.0, 0.0, 0.30),
            "clavicle_r": (0.0, 0.0, -0.30),
        }),
    ]

    rendered = []
    for fname, pose_map in cases:
        set_pose(rig, pose_map)
        out_path = os.path.join(RENDERS_DIR, fname)
        scene.render.filepath = out_path
        bpy.ops.render.render(write_still=True)
        rendered.append(fname)

    # Different body + head morphs & dark skin tone with dual materials (HeadMat + BodyMat)
    set_pose(rig, {"neck_01": (0.15, 0.40, 0.0)})
    macro = TargetService.get_default_macro_info_dict()
    macro["gender"] = 0.0
    macro["weight"] = 0.90
    macro["muscle"] = 0.85
    macro["age"] = 0.75
    TargetService.reapply_macro_details(female, macro)

    dark_head = make_pbr_mat(
        "HeadMat_Dark", "UVMap_Head",
        os.path.join(TEXTURES_DIR, "uvw_head_albedo_dark_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_head_normal_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_skin_roughness_1024.png"),
    )
    dark_body = make_pbr_mat(
        "BodyMat_Dark", "UVMap_Body",
        os.path.join(TEXTURES_DIR, "uvw_body_albedo_dark_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_body_normal_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_skin_roughness_1024.png"),
    )
    female.data.materials[0] = dark_head
    female.data.materials[1] = dark_body
    out_path = os.path.join(RENDERS_DIR, "g4_neck_morph_dark_dual_mat.png")
    scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)
    rendered.append("g4_neck_morph_dark_dual_mat.png")

    with open(os.path.join(OUT_DIR, "stage_g4_renders.json"), "w", encoding="utf-8") as f:
        json.dump({"rendered_files": rendered}, f, indent=2)
    print("STAGE_G4_OK", len(rendered))


if __name__ == "__main__":
    main()
