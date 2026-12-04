import json
import os
import bpy

OUT_DIR = r"K:\UVW\experiments\makehuman_uv_poc"
ASSETS_DIR = os.path.join(OUT_DIR, "assets")


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ASSETS_DIR, "uvw_uv_partitioned.blend"))
    female = bpy.data.objects["MPFB_Female_Base"]
    male = bpy.data.objects["MPFB_Male_Base"]

    fm = female.data
    mm = male.data

    vert_count_match = len(fm.vertices) == len(mm.vertices)
    edge_count_match = len(fm.edges) == len(mm.edges)
    poly_count_match = len(fm.polygons) == len(mm.polygons)

    # Check exact face vertex index tuples
    poly_mismatch_count = 0
    for fp, mp in zip(fm.polygons, mm.polygons):
        if tuple(fp.vertices) != tuple(mp.vertices):
            poly_mismatch_count += 1

    # Check UV layer names and exact UV coordinates per loop
    uv_layer_names_match = [u.name for u in fm.uv_layers] == [u.name for u in mm.uv_layers]
    uv_max_deltas = {}
    for layer_idx, u_layer in enumerate(fm.uv_layers):
        f_uv = u_layer.data
        m_uv = mm.uv_layers[layer_idx].data
        max_d = 0.0
        for a, b in zip(f_uv, m_uv):
            d = max(abs(a.uv.x - b.uv.x), abs(a.uv.y - b.uv.y))
            if d > max_d:
                max_d = d
        uv_max_deltas[u_layer.name] = round(max_d, 6)

    # Check vertex groups & bone weights
    f_vgs = [vg.name for vg in female.vertex_groups]
    m_vgs = [vg.name for vg in male.vertex_groups]
    vg_names_match = (f_vgs == m_vgs)

    weight_diffs = 0
    max_weight_delta = 0.0
    if vg_names_match:
        for fv, mv in zip(fm.vertices, mm.vertices):
            fg = {g.group: g.weight for g in fv.groups}
            mg = {g.group: g.weight for g in mv.groups}
            if fg.keys() != mg.keys():
                weight_diffs += 1
            else:
                for k, w in fg.items():
                    d = abs(w - mg[k])
                    if d > max_weight_delta:
                        max_weight_delta = d

    # Check shape keys (Morph Targets)
    f_sk = [k.name for k in fm.shape_keys.key_blocks] if fm.shape_keys else []
    m_sk = [k.name for k in mm.shape_keys.key_blocks] if mm.shape_keys else []

    # Check 3D vertex coordinate delta (female vs male macrodetail shape)
    pos_diffs = sum(1 for fv, mv in zip(fm.vertices, mm.vertices) if (fv.co - mv.co).length > 1e-4)

    result = {
        "female_verts": len(fm.vertices),
        "male_verts": len(mm.vertices),
        "vert_count_match": vert_count_match,
        "edge_count_match": edge_count_match,
        "poly_count_match": poly_count_match,
        "poly_vertex_tuple_mismatch_count": poly_mismatch_count,
        "uv_layer_names_match": uv_layer_names_match,
        "uv_max_deltas": uv_max_deltas,
        "vertex_group_count": len(f_vgs),
        "vertex_group_names_match": vg_names_match,
        "bone_weight_membership_mismatch_verts": weight_diffs,
        "bone_weight_max_delta": round(max_weight_delta, 6),
        "female_shape_keys": f_sk,
        "male_shape_keys": m_sk,
        "3d_position_different_verts_count": pos_diffs,
    }
    with open(os.path.join(OUT_DIR, "stage_g3_consistency.json"), "w", encoding="utf-8") as f:
        json.dump(result, f, indent=2)
    print("STAGE_G3_OK")


if __name__ == "__main__":
    main()
