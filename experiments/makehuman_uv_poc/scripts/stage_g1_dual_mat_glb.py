import json
import os
import struct
import bpy

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")
TEXTURES_DIR = os.path.join(ASSETS_DIR, "textures")
GLB_DIR = os.path.join(OUT_DIR, "glb")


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


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_clothed_for_glb.blend"))
    female = bpy.data.objects["MPFB_Female_Base"]
    f_rig = female.parent
    cloth = bpy.data.objects["Cloth_female_casualsuit01"]

    head_mat = make_pbr_mat(
        "HeadMat", "UVMap_Head",
        os.path.join(TEXTURES_DIR, "uvw_head_albedo_medium_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_head_normal_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_skin_roughness_1024.png"),
    )
    body_mat = make_pbr_mat(
        "BodyMat", "UVMap_Body",
        os.path.join(TEXTURES_DIR, "uvw_body_albedo_medium_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_body_normal_1024.png"),
        os.path.join(TEXTURES_DIR, "uvw_skin_roughness_1024.png"),
    )

    female.data.materials.clear()
    female.data.materials.append(head_mat)  # slot 0
    female.data.materials.append(body_mat)  # slot 1

    # Assign polygons by z_norm >= 0.835 -> HeadMat (0), < 0.835 -> BodyMat (1)
    mesh = female.data
    body_vg = female.vertex_groups.get("body")
    body_idx = body_vg.index if body_vg else -1
    body_verts = {v.index for v in mesh.vertices if any(g.group == body_idx for g in v.groups)}
    z_vals = [mesh.vertices[vi].co.z for vi in body_verts]
    z_min, z_max = min(z_vals), max(z_vals)
    h = z_max - z_min

    head_polys = 0
    body_polys = 0
    for p in mesh.polygons:
        zc = sum(mesh.vertices[vi].co.z for vi in p.vertices) / len(p.vertices)
        if (zc - z_min) / h >= 0.835:
            p.material_index = 0
            head_polys += 1
        else:
            p.material_index = 1
            body_polys += 1

    bpy.ops.object.select_all(action="DESELECT")
    female.select_set(True)
    cloth.select_set(True)
    if f_rig:
        f_rig.select_set(True)

    glb_path = os.path.join(GLB_DIR, "uvw_female_head_body_mat.glb")
    bpy.ops.export_scene.gltf(
        filepath=glb_path,
        export_format="GLB",
        use_selection=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_skins=True,
        export_morph=True,
        export_apply=False,
    )

    with open(glb_path, "rb") as f:
        magic, ver, length = struct.unpack("<III", f.read(12))
        clen, ctype = struct.unpack("<II", f.read(8))
        gltf = json.loads(f.read(clen).decode("utf-8"))

    # Save dual-material blend for Stage G-4 dynamic neck seam tests
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_dual_mat.blend"))

    report = {
        "glb_path": glb_path,
        "glb_size_bytes": length,
        "head_polys": head_polys,
        "body_polys": body_polys,
        "materials": gltf.get("materials", []),
        "meshes": [
            {
                "name": m.get("name"),
                "primitives": [
                    {
                        "material": p.get("material"),
                        "attributes": sorted(list(p.get("attributes", {}).keys())),
                        "targets_count": len(p.get("targets", [])),
                    }
                    for p in m.get("primitives", [])
                ],
            }
            for m in gltf.get("meshes", [])
        ],
    }
    with open(os.path.join(OUT_DIR, "stage_g1_dual_mat.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
    print("STAGE_G1_DUAL_OK")


if __name__ == "__main__":
    main()
