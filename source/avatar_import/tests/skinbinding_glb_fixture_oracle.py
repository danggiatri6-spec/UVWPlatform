#!/usr/bin/env python3
"""Generate and independently evaluate a deterministic GLB SkinBinding fixture.

Uses only the Python standard library. The oracle reads the serialized GLB
container, JSON chunk, accessors, node graph, and inverse-bind matrices back
from bytes; expected deformation is not copied from in-memory authoring data.
"""
import json
import math
import struct
import tempfile
from pathlib import Path


def mm(a, b):
    return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def inv4(m):
    a = [row[:] + [1.0 if r == c else 0.0 for c in range(4)] for r, row in enumerate(m)]
    for c in range(4):
        pivot = max(range(c, 4), key=lambda r: abs(a[r][c]))
        if abs(a[pivot][c]) < 1e-12:
            raise AssertionError("singular matrix in fixture")
        a[c], a[pivot] = a[pivot], a[c]
        scale = a[c][c]
        a[c] = [v / scale for v in a[c]]
        for r in range(4):
            if r == c:
                continue
            factor = a[r][c]
            a[r] = [a[r][k] - factor * a[c][k] for k in range(8)]
    return [row[4:] for row in a]


def transform_point(m, p):
    v = [p[0], p[1], p[2], 1.0]
    out = [sum(m[r][c] * v[c] for c in range(4)) for r in range(4)]
    return out[:3]


def trs(t, q, s):
    x, y, z, w = q
    r = [
        [1 - 2 * (y*y + z*z), 2 * (x*y - z*w), 2 * (x*z + y*w), 0],
        [2 * (x*y + z*w), 1 - 2 * (x*x + z*z), 2 * (y*z - x*w), 0],
        [2 * (x*z - y*w), 2 * (y*z + x*w), 1 - 2 * (x*x + y*y), 0],
        [0, 0, 0, 1],
    ]
    scale = [[s[0], 0, 0, 0], [0, s[1], 0, 0], [0, 0, s[2], 0], [0, 0, 0, 1]]
    trans = [[1, 0, 0, t[0]], [0, 1, 0, t[1]], [0, 0, 1, t[2]], [0, 0, 0, 1]]
    return mm(mm(trans, r), scale)


def node_local(node):
    if "matrix" in node:
        # Fixture intentionally uses TRS only; matrices are not needed here.
        raise AssertionError("unexpected matrix node")
    return trs(node.get("translation", [0, 0, 0]),
               node.get("rotation", [0, 0, 0, 1]),
               node.get("scale", [1, 1, 1]))


def globals_from_nodes(nodes):
    parents = {}
    for parent, node in enumerate(nodes):
        for child in node.get("children", []):
            assert child not in parents
            parents[child] = parent
    result = []
    for i, node in enumerate(nodes):
        parent = parents.get(i)
        local = node_local(node)
        result.append(local if parent is None else mm(result[parent], local))
    return result


def append_aligned(blob, data):
    while len(blob) % 4:
        blob.append(0)
    offset = len(blob)
    blob.extend(data)
    return offset, len(data)


def make_glb():
    blob = bytearray()
    views = []
    accessors = []

    def add_accessor(raw, component_type, count, kind, normalized=False):
        offset, length = append_aligned(blob, raw)
        view_index = len(views)
        views.append({"buffer": 0, "byteOffset": offset, "byteLength": length})
        accessor = {"bufferView": view_index, "componentType": component_type,
                    "count": count, "type": kind}
        if normalized:
            accessor["normalized"] = True
        accessors.append(accessor)
        return len(accessors) - 1

    positions = [(0.13, -0.27, 0.41), (1.17, 0.23, -0.19), (-0.31, 0.89, 0.57)]
    pos_accessor = add_accessor(struct.pack("<9f", *(v for p in positions for v in p)), 5126, 3, "VEC3")
    # glTF requires min/max on POSITION attribute accessors.
    accessors[pos_accessor]["min"] = [min(p[k] for p in positions) for k in range(3)]
    accessors[pos_accessor]["max"] = [max(p[k] for p in positions) for k in range(3)]
    joint_accessor = add_accessor(bytes([0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0]), 5121, 3, "VEC4")
    weights = [(0.35, 0.65, 0, 0), (0.20, 0.80, 0, 0), (0.75, 0.25, 0, 0)]
    weight_accessor = add_accessor(struct.pack("<12f", *(v for p in weights for v in p)), 5126, 3, "VEC4")
    index_accessor = add_accessor(struct.pack("<3H", 0, 1, 2), 5123, 3, "SCALAR")

    half = math.radians(15.0)
    quarter = math.radians(10.0)
    nodes = [
        {"name": "SceneRoot", "children": [1, 4, 5]},
        {"name": "JointRoot", "translation": [1, 0, 0], "children": [2]},
        {"name": "HelperTransform", "translation": [0, 1, 0],
         "rotation": [0, 0, math.sin(half), math.cos(half)], "scale": [1, 2, 1], "children": [3]},
        {"name": "JointTip", "translation": [0, 0, 1]},
        {"name": "MeshNodeReference", "translation": [2, 0, 0],
         "rotation": [0, math.sin(math.pi/4), 0, math.cos(math.pi/4)],
         "scale": [2, 1, 0.5], "mesh": 0, "skin": 0},
        {"name": "MeshNodeReuse", "translation": [-3, 0, 1],
         "rotation": [0, 0, math.sin(quarter), math.cos(quarter)],
         "scale": [1, 1.5, 1], "mesh": 0, "skin": 0},
    ]
    node_globals = globals_from_nodes(nodes)
    # glTF IBM order follows Skin.joints, deliberately [Node 3, Node 1].
    skin_joint_nodes = [3, 1]
    ibm_values = []
    for joint_node in skin_joint_nodes:
        ibm = mm(inv4(node_globals[joint_node]), node_globals[4])
        # glTF MAT4 accessor values are serialized column-major.
        ibm_values.extend(ibm[r][c] for c in range(4) for r in range(4))
    ibm_accessor = add_accessor(struct.pack("<32f", *ibm_values), 5126, 2, "MAT4")

    doc = {
        "asset": {"version": "2.0", "generator": "uvw-skinbinding-fixture"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "buffers": [{"byteLength": len(blob)}],
        "bufferViews": views,
        "accessors": accessors,
        "meshes": [{"name": "SharedMesh", "primitives": [{
            "attributes": {"POSITION": pos_accessor, "JOINTS_0": joint_accessor, "WEIGHTS_0": weight_accessor},
            "indices": index_accessor, "mode": 4
        }]}],
        "nodes": nodes,
        "skins": [{"name": "SharedSkin", "skeleton": 1, "joints": skin_joint_nodes,
                   "inverseBindMatrices": ibm_accessor}],
    }
    json_bytes = json.dumps(doc, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    while len(json_bytes) % 4:
        json_bytes += b" "
    while len(blob) % 4:
        blob.append(0)
    total = 12 + 8 + len(json_bytes) + 8 + len(blob)
    return (struct.pack("<4sII", b"glTF", 2, total) +
            struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes +
            struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))


def parse_glb(data):
    magic, version, total = struct.unpack_from("<4sII", data, 0)
    assert magic == b"glTF" and version == 2 and total == len(data)
    offset = 12
    chunks = []
    while offset < total:
        length, kind = struct.unpack_from("<II", data, offset)
        offset += 8
        chunks.append((kind, data[offset:offset + length]))
        offset += length
    json_chunk = next(payload for kind, payload in chunks if kind == 0x4E4F534A)
    bin_chunk = next(payload for kind, payload in chunks if kind == 0x004E4942)
    return json.loads(json_chunk.decode("utf-8")), bin_chunk


def read_accessor(doc, binary, index):
    accessor = doc["accessors"][index]
    view = doc["bufferViews"][accessor["bufferView"]]
    assert view["buffer"] == 0
    component = accessor["componentType"]
    formats = {5121: ("B", 1), 5123: ("H", 2), 5126: ("f", 4)}
    fmt, width = formats[component]
    arity = {"SCALAR": 1, "VEC3": 3, "VEC4": 4, "MAT4": 16}[accessor["type"]]
    stride = view.get("byteStride", width * arity)
    start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    assert start + (accessor["count"] - 1) * stride + width * arity <= view.get("byteOffset", 0) + view["byteLength"]
    result = []
    for i in range(accessor["count"]):
        values = struct.unpack_from("<" + fmt * arity, binary, start + i * stride)
        result.append(values)
    return result


def close_vec(a, b, eps=2e-5):
    assert max(abs(x - y) for x, y in zip(a, b)) <= eps, (a, b)


def run_oracle():
    glb = make_glb()
    # Materialize an actual .glb file and read it back from disk.
    with tempfile.TemporaryDirectory(prefix="uvw-skinbinding-") as temp_dir:
        fixture_path = Path(temp_dir) / "skinbinding_shared_mesh.glb"
        fixture_path.write_bytes(glb)
        serialized_glb = fixture_path.read_bytes()
    doc, binary = parse_glb(serialized_glb)  # Read serialized bytes, not authoring objects.
    nodes = doc["nodes"]
    skins = doc["skins"]
    assert len(skins) == 1
    skin = skins[0]
    assert skin["joints"] == [3, 1]
    mesh_nodes = [i for i, n in enumerate(nodes) if n.get("mesh") == 0]
    assert mesh_nodes == [4, 5]
    assert all(nodes[i].get("skin") == 0 for i in mesh_nodes)

    globals_bind = globals_from_nodes(nodes)
    ibm_rows = read_accessor(doc, binary, skin["inverseBindMatrices"])
    inverse_binds = []
    for flat in ibm_rows:
        # Decode glTF column-major MAT4 into row-major oracle representation.
        inverse_binds.append([[flat[c * 4 + r] for c in range(4)] for r in range(4)])
    for ordinal, joint_node in enumerate(skin["joints"]):
        expected_ibm = mm(inv4(globals_bind[joint_node]), globals_bind[4])
        for r in range(4):
            close_vec(inverse_binds[ordinal][r], expected_ibm[r], 2e-5)

    # The reference Mesh Node's local bind palette is identity. The reused
    # Mesh Node is not required to have an identity local palette.
    for ordinal, joint_node in enumerate(skin["joints"]):
        palette = mm(mm(inv4(globals_bind[4]), globals_bind[joint_node]), inverse_binds[ordinal])
        identity = [[1.0 if r == c else 0.0 for c in range(4)] for r in range(4)]
        for r in range(4):
            close_vec(palette[r], identity[r], 2e-5)

    position_accessor_index = doc["meshes"][0]["primitives"][0]["attributes"]["POSITION"]
    position_accessor = doc["accessors"][position_accessor_index]
    assert "min" in position_accessor and "max" in position_accessor
    pos = read_accessor(doc, binary, position_accessor_index)
    joints = read_accessor(doc, binary, doc["meshes"][0]["primitives"][0]["attributes"]["JOINTS_0"])
    weights = read_accessor(doc, binary, doc["meshes"][0]["primitives"][0]["attributes"]["WEIGHTS_0"])
    # Animate JointRoot; HelperTransform remains an ordinary non-joint node.
    animated_nodes = [dict(n) for n in nodes]
    animated_nodes[1] = dict(animated_nodes[1], rotation=[0, math.sin(0.215), 0, math.cos(0.215)])
    globals_anim = globals_from_nodes(animated_nodes)
    world_joint_palette = [mm(globals_anim[node], inverse_binds[o])
                           for o, node in enumerate(skin["joints"])]

    outputs = []
    for mesh_node in mesh_nodes:
        mesh_global = globals_anim[mesh_node]
        instance_positions = []
        for vertex in range(len(pos)):
            out = [0.0, 0.0, 0.0]
            for lane in range(4):
                weight = weights[vertex][lane]
                if weight == 0:
                    continue
                ordinal = joints[vertex][lane]
                assert ordinal < len(world_joint_palette)
                transformed = transform_point(world_joint_palette[ordinal], pos[vertex])
                out = [out[k] + weight * transformed[k] for k in range(3)]
            # This is the glTF mesh-local factorization. Multiplying by the
            # Mesh Node global cancels inverse(meshGlobal); compare to world palette.
            local_palette_result = [0.0, 0.0, 0.0]
            for lane in range(4):
                weight = weights[vertex][lane]
                if weight == 0:
                    continue
                ordinal = joints[vertex][lane]
                local_palette = mm(mm(inv4(mesh_global), globals_anim[skin["joints"][ordinal]]),
                                   inverse_binds[ordinal])
                transformed = transform_point(local_palette, pos[vertex])
                local_palette_result = [local_palette_result[k] + weight * transformed[k] for k in range(3)]
            # transform_point(meshGlobal, ...) is the required outer transform.
            local_world = transform_point(mesh_global, local_palette_result)
            close_vec(local_world, out)
            instance_positions.append(out)
        outputs.append(instance_positions)
    for a, b in zip(outputs[0], outputs[1]):
        close_vec(a, b)

    # Explicitly prove that the reused node's mesh-local palette differs.
    p0 = mm(mm(inv4(globals_anim[4]), globals_anim[skin["joints"][0]]), inverse_binds[0])
    p1 = mm(mm(inv4(globals_anim[5]), globals_anim[skin["joints"][0]]), inverse_binds[0])
    assert any(abs(p0[r][c] - p1[r][c]) > 1e-6 for r in range(4) for c in range(4))
    print("SkinBinding GLB fixture/oracle: PASS (serialized IBM, shared Skin, helper node, two Mesh Nodes)")


if __name__ == "__main__":
    run_oracle()
