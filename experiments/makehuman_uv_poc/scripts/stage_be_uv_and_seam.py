import json
import math
import os
import time
import bpy
from mathutils import Vector

from bl_ext.user_default.mpfb.services.humanservice import HumanService
from bl_ext.user_default.mpfb.services.targetservice import TargetService

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")
RENDERS_DIR = os.path.join(OUT_DIR, "renders")
TEXTURES_DIR = os.path.join(ASSETS_DIR, "textures")
os.makedirs(TEXTURES_DIR, exist_ok=True)
os.makedirs(RENDERS_DIR, exist_ok=True)


def get_body_polys_and_bounds(obj):
    mesh = obj.data
    body_vg = obj.vertex_groups.get("body")
    body_idx = body_vg.index if body_vg else -1
    body_verts = {
        v.index for v in mesh.vertices
        if any(g.group == body_idx for g in v.groups)
    }
    body_polys = [
        p.index for p in mesh.polygons
        if all(vi in body_verts for vi in p.vertices)
    ]
    z_vals = [mesh.vertices[vi].co.z for vi in body_verts]
    z_min, z_max = min(z_vals), max(z_vals)
    return body_verts, set(body_polys), z_min, z_max - z_min


def create_three_uv_channels(obj):
    """
    Preserves UV Set 0 (UVMap_Legacy) 100% intact.
    Adds UV Set 1 (UVMap_Head) and UV Set 2 (UVMap_Body) without modifying mesh topology or vertex indices.
    """
    mesh = obj.data
    assert len(mesh.uv_layers) >= 1
    uv_legacy = mesh.uv_layers[0]
    uv_legacy.name = "UVMap_Legacy"

    # Remove extra if re-running
    while len(mesh.uv_layers) > 1:
        mesh.uv_layers.remove(mesh.uv_layers[-1])

    uv_head = mesh.uv_layers.new(name="UVMap_Head", do_init=True)
    uv_body = mesh.uv_layers.new(name="UVMap_Body", do_init=True)

    body_verts, body_polys, z_min, height = get_body_polys_and_bounds(obj)

    # Neck transition band: z_norm in [0.815, 0.855]
    # Head covers z_norm >= 0.815 (Face, Ears, Scalp, Neck Upper + transition)
    # Body covers z_norm <= 0.855 (Neck Lower + transition, Torso, Arms, Hands, Legs, Feet)
    # Using cylindrical/planar projection normalized cleanly into [0.02, 0.98]^2 for non-overlapping UV packing
    # Wait: better yet, remap MakeHuman's existing artist-authored UV islands into Head vs Body atlases!
    # Let's inspect each polygon's z_norm center and original UV to pack Head islands & Body islands cleanly.

    leg_data = uv_legacy.data
    head_data = uv_head.data
    body_data = uv_body.data

    head_poly_indices = []
    body_poly_indices = []

    for p_idx in body_polys:
        poly = mesh.polygons[p_idx]
        z_center = sum(mesh.vertices[vi].co.z for vi in poly.vertices) / len(poly.vertices)
        z_norm = (z_center - z_min) / height
        if z_norm >= 0.815:
            head_poly_indices.append(p_idx)
        if z_norm <= 0.855:
            body_poly_indices.append(p_idx)

    # Compute bounding boxes of Head vs Body in Legacy UV space
    # Note: Ears in Legacy UV are small islands at u=[0.01..0.15], v=[0.54..0.64], while main head is u=[0.64..0.99], v=[0.01..0.82]
    # Pack Head (main head + ears) into [0.02, 0.98] x [0.02, 0.98]:
    # Main head (u > 0.55) -> [0.04, 0.78] x [0.04, 0.96]
    # Left/Right ears (u <= 0.55) -> [0.80, 0.96] x [0.50, 0.92]
    head_main_loops = []
    head_ear_loops = []
    for p_idx in head_poly_indices:
        poly = mesh.polygons[p_idx]
        avg_u = sum(leg_data[li].uv.x for li in poly.loop_indices) / len(poly.loop_indices)
        if avg_u > 0.55:
            head_main_loops.extend(poly.loop_indices)
        else:
            head_ear_loops.extend(poly.loop_indices)

    def remap_loops(loop_indices, target_data, dst_u0, dst_u1, dst_v0, dst_v1):
        if not loop_indices:
            return
        us = [leg_data[li].uv.x for li in loop_indices]
        vs = [leg_data[li].uv.y for li in loop_indices]
        u0, u1 = min(us), max(us)
        v0, v1 = min(vs), max(vs)
        du = max(u1 - u0, 1e-5)
        dv = max(v1 - v0, 1e-5)
        for li in loop_indices:
            u = (leg_data[li].uv.x - u0) / du
            v = (leg_data[li].uv.y - v0) / dv
            target_data[li].uv.x = dst_u0 + u * (dst_u1 - dst_u0)
            target_data[li].uv.y = dst_v0 + v * (dst_v1 - dst_v0)

    # Park all unused/helper loops in [0, 0]
    for i in range(len(head_data)):
        head_data[i].uv = (0.0, 0.0)
        body_data[i].uv = (0.0, 0.0)

    remap_loops(head_main_loops, head_data, 0.04, 0.78, 0.04, 0.96)
    remap_loops(head_ear_loops, head_data, 0.80, 0.96, 0.48, 0.94)

    # Body UV: Torso + Arms + Legs + Hands + Feet (u in [0.009..0.763] in legacy, plus neck lower up to 0.99)
    # Remap body main (u <= 0.77) to [0.02, 0.86] x [0.02, 0.98], and neck-lower collar (u > 0.77) to [0.88, 0.98] x [0.60, 0.96]
    body_main_loops = []
    body_neck_loops = []
    for p_idx in body_poly_indices:
        poly = mesh.polygons[p_idx]
        avg_u = sum(leg_data[li].uv.x for li in poly.loop_indices) / len(poly.loop_indices)
        if avg_u <= 0.77:
            body_main_loops.extend(poly.loop_indices)
        else:
            body_neck_loops.extend(poly.loop_indices)

    remap_loops(body_main_loops, body_data, 0.02, 0.86, 0.02, 0.98)
    remap_loops(body_neck_loops, body_data, 0.88, 0.98, 0.55, 0.95)

    # Create NeckBlend vertex color / color attribute for smooth neck transition!
    # neck_weight = 1.0 on Head, 0.0 on Body, smooth ramp in [0.815, 0.855]
    if "UVW_NeckBlend" in mesh.color_attributes:
        mesh.color_attributes.remove(mesh.color_attributes["UVW_NeckBlend"])
    attr = mesh.color_attributes.new(name="UVW_NeckBlend", type="FLOAT_COLOR", domain="POINT")
    for v in mesh.vertices:
        if v.index in body_verts:
            z_norm = (v.co.z - z_min) / height
            if z_norm <= 0.815:
                w = 0.0
            elif z_norm >= 0.855:
                w = 1.0
            else:
                w = (z_norm - 0.815) / (0.855 - 0.815)
        else:
            w = 1.0
        attr.data[v.index].color = (w, w, w, 1.0)

    return {
        "head_poly_count": len(head_poly_indices),
        "body_poly_count": len(body_poly_indices),
        "overlap_neck_band_poly_count": len(set(head_poly_indices) & set(body_poly_indices)),
        "uv_layers": [uv.name for uv in mesh.uv_layers],
    }


def compute_uv_metrics(obj, uv_layer_index, poly_filter):
    mesh = obj.data
    uv_data = mesh.uv_layers[uv_layer_index].data
    total_uv_area = 0.0
    total_3d_area = 0.0
    ratios = []
    for p_idx in poly_filter:
        poly = mesh.polygons[p_idx]
        if poly.area <= 1e-10:
            continue
        # Shoelace area in UV space
        uvs = [uv_data[li].uv for li in poly.loop_indices]
        area_uv = 0.0
        for i in range(len(uvs)):
            j = (i + 1) % len(uvs)
            area_uv += uvs[i].x * uvs[j].y - uvs[j].x * uvs[i].y
        area_uv = abs(area_uv) * 0.5
        total_uv_area += area_uv
        total_3d_area += poly.area
        ratios.append(area_uv / poly.area)
    mean_ratio = sum(ratios) / len(ratios) if ratios else 0.0
    variance = sum((r - mean_ratio) ** 2 for r in ratios) / len(ratios) if ratios else 0.0
    return {
        "uv_utilization_pct": round(min(total_uv_area, 1.0) * 100.0, 2),
        "total_3d_area_m2": round(total_3d_area, 4),
        "stretch_cv": round(math.sqrt(variance) / max(mean_ratio, 1e-8), 4),
    }


def generate_skin_textures(size, tone_name, base_rgb):
    """Generates procedural CC0 Head & Body Albedo, Normal, Roughness PNGs."""
    paths = {}
    for part in ("head", "body"):
        # Albedo
        alb_name = f"uvw_{part}_albedo_{tone_name}_{size}.png"
        alb_path = os.path.join(TEXTURES_DIR, alb_name)
        img = bpy.data.images.new(alb_name, width=size, height=size, alpha=False)
        px = [base_rgb[0], base_rgb[1], base_rgb[2], 1.0] * (size * size)
        # Add subtle pore/freckle micro-variation without changing neck edge color
        for y in range(0, size, 4):
            idx = (y * size + (y * 7) % size) * 4
            px[idx] = max(0.0, base_rgb[0] - 0.025)
            px[idx + 1] = max(0.0, base_rgb[1] - 0.025)
            px[idx + 2] = max(0.0, base_rgb[2] - 0.02)
        img.pixels.foreach_set(px)
        img.filepath_raw = alb_path
        img.file_format = "PNG"
        img.save()
        paths[f"{part}_albedo"] = alb_path

        # Normal (flat tangent-space normal 0.5, 0.5, 1.0)
        nrm_name = f"uvw_{part}_normal_{size}.png"
        nrm_path = os.path.join(TEXTURES_DIR, nrm_name)
        nrm = bpy.data.images.new(nrm_name, width=size, height=size, alpha=False)
        nrm.colorspace_settings.name = "Non-Color"
        nrm.pixels.foreach_set([0.5, 0.5, 1.0, 1.0] * (size * size))
        nrm.filepath_raw = nrm_path
        nrm.file_format = "PNG"
        nrm.save()
        paths[f"{part}_normal"] = nrm_path

    # Roughness (512 or size)
    r_size = min(size, 1024)
    rgh_name = f"uvw_skin_roughness_{r_size}.png"
    rgh_path = os.path.join(TEXTURES_DIR, rgh_name)
    rgh = bpy.data.images.new(rgh_name, width=r_size, height=r_size, alpha=False)
    rgh.colorspace_settings.name = "Non-Color"
    rgh.pixels.foreach_set([0.52, 0.52, 0.52, 1.0] * (r_size * r_size))
    rgh.filepath_raw = rgh_path
    rgh.file_format = "PNG"
    rgh.save()
    paths["roughness"] = rgh_path
    return paths


def build_neck_blend_material(name, tex_paths):
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    # UV nodes
    uv_head = nt.nodes.new("ShaderNodeUVMap")
    uv_head.uv_map = "UVMap_Head"
    uv_body = nt.nodes.new("ShaderNodeUVMap")
    uv_body.uv_map = "UVMap_Body"

    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "UVW_NeckBlend"

    # Head & Body Albedo
    tex_head = nt.nodes.new("ShaderNodeTexImage")
    tex_head.image = bpy.data.images.load(tex_paths["head_albedo"], check_existing=True)
    tex_body = nt.nodes.new("ShaderNodeTexImage")
    tex_body.image = bpy.data.images.load(tex_paths["body_albedo"], check_existing=True)
    nt.links.new(uv_head.outputs["UV"], tex_head.inputs["Vector"])
    nt.links.new(uv_body.outputs["UV"], tex_body.inputs["Vector"])

    mix_alb = nt.nodes.new("ShaderNodeMix")
    mix_alb.data_type = "RGBA"
    nt.links.new(attr.outputs["Fac"], mix_alb.inputs["Factor"])
    nt.links.new(tex_body.outputs["Color"], mix_alb.inputs["A"])
    nt.links.new(tex_head.outputs["Color"], mix_alb.inputs["B"])
    nt.links.new(mix_alb.outputs["Result"], bsdf.inputs["Base Color"])

    # Roughness
    tex_rgh = nt.nodes.new("ShaderNodeTexImage")
    tex_rgh.image = bpy.data.images.load(tex_paths["roughness"], check_existing=True)
    tex_rgh.image.colorspace_settings.name = "Non-Color"
    nt.links.new(uv_body.outputs["UV"], tex_rgh.inputs["Vector"])
    nt.links.new(tex_rgh.outputs["Color"], bsdf.inputs["Roughness"])

    # Normal
    tex_nrm = nt.nodes.new("ShaderNodeTexImage")
    tex_nrm.image = bpy.data.images.load(tex_paths["head_normal"], check_existing=True)
    tex_nrm.image.colorspace_settings.name = "Non-Color"
    nrm_map = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(uv_head.outputs["UV"], tex_nrm.inputs["Vector"])
    nt.links.new(tex_nrm.outputs["Color"], nrm_map.inputs["Color"])
    nt.links.new(nrm_map.outputs["Normal"], bsdf.inputs["Normal"])

    return mat


def setup_render_scene(target_loc, cam_loc, look_at):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE_NEXT"
    scene.render.resolution_x = 960
    scene.render.resolution_y = 720

    # Light
    light_data = bpy.data.lights.new(name="KeyLight", type="AREA")
    light_data.energy = 120.0
    light_obj = bpy.data.objects.new(name="KeyLight", object_data=light_data)
    scene.collection.objects.link(light_obj)
    light_obj.location = (1.5, -1.8, 2.2)

    rim_data = bpy.data.lights.new(name="RimLight", type="AREA")
    rim_data.energy = 80.0
    rim_obj = bpy.data.objects.new(name="RimLight", object_data=rim_data)
    scene.collection.objects.link(rim_obj)
    rim_obj.location = (-1.4, 1.5, 2.0)

    cam_data = bpy.data.cameras.new("Cam")
    cam_obj = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam_obj)
    cam_obj.location = cam_loc
    direction = Vector(look_at) - cam_obj.location
    cam_obj.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam_obj
    return scene


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "base_male_female.blend"))

    female = bpy.data.objects["MPFB_Female_Base"]
    male = bpy.data.objects["MPFB_Male_Base"]

    # Center female at origin for clean neck closeups, hide male temporarily
    female.location.x = 0.0
    if female.parent:
        female.parent.location.x = 0.0
    male.hide_render = True

    f_uv = create_three_uv_channels(female)
    m_uv = create_three_uv_channels(male)

    # Verify vertex count & topology unchanged
    assert len(female.data.vertices) == 19158
    assert len(male.data.vertices) == 19158

    _, f_body_polys, f_zmin, f_h = get_body_polys_and_bounds(female)
    head_polys = {
        pi for pi in f_body_polys
        if (sum(female.data.vertices[vi].co.z for vi in female.data.polygons[pi].vertices) / 4.0 - f_zmin) / f_h >= 0.815
    }
    body_polys = {
        pi for pi in f_body_polys
        if (sum(female.data.vertices[vi].co.z for vi in female.data.polygons[pi].vertices) / 4.0 - f_zmin) / f_h <= 0.855
    }

    uv_metrics = {
        "legacy_uv_body": compute_uv_metrics(female, 0, f_body_polys),
        "head_uv": compute_uv_metrics(female, 1, head_polys),
        "body_uv": compute_uv_metrics(female, 2, body_polys),
    }

    # Generate 512, 1024, 2048 textures & measure file size + load time (Stage C)
    budget_results = {}
    for res in (512, 1024, 2048):
        t0 = time.perf_counter()
        paths = generate_skin_textures(res, "medium", (0.76, 0.56, 0.45))
        t1 = time.perf_counter()
        total_bytes = sum(os.path.getsize(p) for p in paths.values())
        # Estimated uncompressed GPU RGBA8 VRAM (width * height * 4 * 1.33 mipmaps)
        est_vram_mb = round((2 * res * res * 4 + 2 * res * res * 4 + min(res, 1024) ** 2 * 4) * 1.33 / (1024 * 1024), 2)
        budget_results[str(res)] = {
            "disk_png_bytes": total_bytes,
            "disk_png_mb": round(total_bytes / (1024 * 1024), 3),
            "est_vram_rgba8_mip_mb": est_vram_mb,
            "gen_save_sec": round(t1 - t0, 3),
        }

    # Build neck blend material with 1024x1024 medium skin tone & render neutral neck closeup
    med_paths = generate_skin_textures(1024, "medium", (0.76, 0.56, 0.45))
    mat_med = build_neck_blend_material("UVW_Skin_Medium_1024", med_paths)
    female.data.materials.clear()
    female.data.materials.append(mat_med)

    scene = setup_render_scene((0, 0, 1.42), (0.0, -0.55, 1.44), (0.0, 0.0, 1.40))
    scene.render.filepath = os.path.join(RENDERS_DIR, "neck_seam_neutral.png")
    bpy.ops.render.render(write_still=True)

    # Render rotated/nodded head pose to test neck seam under deformation
    rig = female.parent
    if rig and rig.type == "ARMATURE":
        bpy.context.view_layer.objects.active = rig
        bpy.ops.object.mode_set(mode="POSE")
        for bname in ("neck_01", "head", "Neck", "Head"):
            if bname in rig.pose.bones:
                pb = rig.pose.bones[bname]
                pb.rotation_mode = "XYZ"
                pb.rotation_euler = (0.28, 0.0, 0.52)
                break
        bpy.ops.object.mode_set(mode="OBJECT")
        scene.render.filepath = os.path.join(RENDERS_DIR, "neck_seam_head_turn_nod.png")
        bpy.ops.render.render(write_still=True)

    # Test dark skin tone under rim lighting
    dark_paths = generate_skin_textures(1024, "dark", (0.34, 0.21, 0.14))
    mat_dark = build_neck_blend_material("UVW_Skin_Dark_1024", dark_paths)
    female.data.materials[0] = mat_dark
    scene.render.filepath = os.path.join(RENDERS_DIR, "neck_seam_dark_tone.png")
    bpy.ops.render.render(write_still=True)

    # Restore medium material & neutral pose, save UV-equipped blend
    female.data.materials[0] = mat_med
    if rig and rig.type == "ARMATURE":
        for pb in rig.pose.bones:
            pb.rotation_euler = (0.0, 0.0, 0.0)
    male.hide_render = False
    female.location.x = -0.8
    if female.parent:
        female.parent.location.x = -0.8

    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_uv_partitioned.blend"))

    report = {
        "female_uv": f_uv,
        "male_uv": m_uv,
        "uv_metrics": uv_metrics,
        "texture_budget_results": budget_results,
        "topology_preserved_vert_count": len(female.data.vertices),
    }
    with open(os.path.join(OUT_DIR, "stage_be_metrics.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
    print("STAGE_BE_OK")


if __name__ == "__main__":
    main()
