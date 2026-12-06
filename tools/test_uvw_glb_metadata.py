from __future__ import annotations
import json
import struct
import tempfile
import unittest
from pathlib import Path
from uvw_glb_metadata import (
    GlbContractError, MAGIC, VERSION, JSON_CHUNK, BIN_CHUNK, inject, inject_per_mesh, validate, read_glb, get_binary, resolve_source_accessor, validate_skin_contract
)


def fixture(path, ids=(0, 1, 2, 0), component=5121, normalized=False, shared_attribute=False):
    width, fmt = {5121: (1, "<B"), 5123: (2, "<H"), 5125: (4, "<I"), 5126: (4, "<f")}[component]
    pos = bytes(len(ids) * 12)
    src = b"".join(struct.pack(fmt, x) for x in ids)
    binary = pos + src
    doc = {
        "asset": {"version": "2.0"},
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": [
            {"buffer": 0, "byteOffset": 0, "byteLength": len(pos)},
            {"buffer": 0, "byteOffset": len(pos), "byteLength": len(src)}],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": len(ids), "type": "VEC3"},
            {"bufferView": 1, "componentType": component, "count": len(ids),
             "type": "SCALAR", **({"normalized": True} if normalized else {})},
        ] + ([{"bufferView": 1, "componentType": 5126,
               "count": len(ids), "type": "VEC3"}] if shared_attribute else []),
        "meshes": [{"primitives": [{"attributes": {
            "POSITION": 0, "_UVW_SOURCE_VERTEX_ID": 1,
            **({"NORMAL": 2} if shared_attribute else {})
        }}]}],
    }
    binary += b"\0" * ((-len(binary)) % 4)
    js = json.dumps(doc, separators=(",", ":")).encode()
    js += b" " * ((-len(js)) % 4)
    total = 12 + 8 + len(js) + 8 + len(binary)
    path.write_bytes(struct.pack("<III", MAGIC, VERSION, total) +
                     struct.pack("<II", len(js), JSON_CHUNK) + js +
                     struct.pack("<II", len(binary), BIN_CHUNK) + binary)


def multi_mesh_fixture(path, garment_ids=(0, 1, 2), body_ids=(10, 11, 12)):
    binary = bytearray()
    views, accessors, meshes = [], [], []
    for name, ids in (("Dress", garment_ids), ("Body", body_ids)):
        while len(binary) % 4:
            binary.append(0)
        pos_offset = len(binary)
        binary.extend(bytes(len(ids) * 12))
        pos_view = len(views)
        views.append({"buffer": 0, "byteOffset": pos_offset, "byteLength": len(ids) * 12})
        pos_accessor = len(accessors)
        accessors.append({"bufferView": pos_view, "componentType": 5126,
                          "count": len(ids), "type": "VEC3"})
        while len(binary) % 4:
            binary.append(0)
        source_offset = len(binary)
        binary.extend(b"".join(struct.pack("<I", value) for value in ids))
        source_view = len(views)
        views.append({"buffer": 0, "byteOffset": source_offset, "byteLength": len(ids) * 4})
        source_accessor = len(accessors)
        accessors.append({"bufferView": source_view, "componentType": 5125,
                          "count": len(ids), "type": "SCALAR"})
        meshes.append({
            "name": name,
            "primitives": [{"attributes": {
                "POSITION": pos_accessor, "_UVW_SOURCE_VERTEX_ID": source_accessor
            }}],
        })
    doc = {
        "asset": {"version": "2.0"},
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": views,
        "accessors": accessors,
        "meshes": meshes,
        "nodes": [{"name": "DressObject", "mesh": 0}, {"name": "BodyObject", "mesh": 1}],
    }
    payload = json.dumps(doc, separators=(",", ":")).encode()
    payload += b" " * ((-len(payload)) % 4)
    binary.extend(b"\0" * ((-len(binary)) % 4))
    total = 12 + 8 + len(payload) + 8 + len(binary)
    path.write_bytes(struct.pack("<III", MAGIC, VERSION, total) +
                     struct.pack("<II", len(payload), JSON_CHUNK) + payload +
                     struct.pack("<II", len(binary), BIN_CHUNK) + binary)


class ExportMetadataTests(unittest.TestCase):
    def test_injects_independent_source_topologies_per_mesh(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "multi.glb"
            multi_mesh_fixture(path)
            metadata = {
                "DressObject": {
                    "topology_id": "female-casualsuit01",
                    "topology_version": "1.0",
                    "source_vertex_count": 3,
                },
                "Body": {
                    "topology_id": "hm08",
                    "topology_version": "8.0",
                    "source_vertex_count": 20,
                },
            }
            self.assertEqual(inject_per_mesh(path, path, metadata), 2)
            doc, chunks = read_glb(path)
            self.assertNotIn("uvwSourceTopology", doc["asset"].get("extras", {}))
            self.assertEqual(doc["meshes"][0]["extras"]["uvwSourceTopology"], "female-casualsuit01")
            self.assertEqual(doc["meshes"][0]["extras"]["uvwSourceVertexCount"], 3)
            self.assertEqual(doc["meshes"][1]["extras"]["uvwSourceTopology"], "hm08")
            self.assertEqual(doc["meshes"][1]["extras"]["uvwSourceVertexCount"], 20)
            self.assertEqual(
                doc["meshes"][1]["primitives"][0]["extras"]["uvwSourceTopologyVersion"], "8.0"
            )

    def test_per_mesh_injection_rejects_source_id_outside_its_own_domain(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "bad_multi.glb"
            multi_mesh_fixture(path, garment_ids=(0, 1, 3))
            metadata = {
                "Dress": {"topology_id": "dress", "topology_version": "1", "source_vertex_count": 3},
                "Body": {"topology_id": "body", "topology_version": "1", "source_vertex_count": 20},
            }
            with self.assertRaisesRegex(GlbContractError, "Mesh 0 source ID 3"):
                inject_per_mesh(path, path, metadata)

    def test_per_mesh_injection_requires_metadata_for_every_mesh(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "missing.glb"
            multi_mesh_fixture(path)
            metadata = {
                "Dress": {"topology_id": "dress", "topology_version": "1", "source_vertex_count": 3},
            }
            with self.assertRaisesRegex(GlbContractError, "no per-mesh source metadata"):
                inject_per_mesh(path, path, metadata)

    def test_per_mesh_rejects_source_accessor_shared_across_domains(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "shared_domain_accessor.glb"
            multi_mesh_fixture(path)
            doc, chunks = read_glb(path)
            doc["meshes"][1]["primitives"][0]["attributes"]["_UVW_SOURCE_VERTEX_ID"] = 1
            payload = json.dumps(doc, separators=(",", ":")).encode()
            payload += b" " * ((-len(payload)) % 4)
            binary = get_binary(doc, chunks)
            binary += b"\\0" * ((-len(binary)) % 4)
            total = 12 + 8 + len(payload) + 8 + len(binary)
            path.write_bytes(struct.pack("<III", MAGIC, VERSION, total) +
                             struct.pack("<II", len(payload), JSON_CHUNK) + payload +
                             struct.pack("<II", len(binary), BIN_CHUNK) + binary)
            metadata = {
                "Dress": {"topology_id": "dress", "topology_version": "1", "source_vertex_count": 3},
                "Body": {"topology_id": "body", "topology_version": "1", "source_vertex_count": 20},
            }
            with self.assertRaisesRegex(GlbContractError, "shared across different topology domains"):
                inject_per_mesh(path, path, metadata)

    def test_per_mesh_rejects_source_accessor_reused_as_normal(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / "shared_semantic_accessor.glb"
            multi_mesh_fixture(path)
            doc, chunks = read_glb(path)
            doc["meshes"][0]["primitives"][0]["attributes"]["NORMAL"] = 1
            payload = json.dumps(doc, separators=(",", ":")).encode()
            payload += b" " * ((-len(payload)) % 4)
            binary = get_binary(doc, chunks)
            binary += b"\\0" * ((-len(binary)) % 4)
            total = 12 + 8 + len(payload) + 8 + len(binary)
            path.write_bytes(struct.pack("<III", MAGIC, VERSION, total) +
                             struct.pack("<II", len(payload), JSON_CHUNK) + payload +
                             struct.pack("<II", len(binary), BIN_CHUNK) + binary)
            metadata = {
                "Dress": {"topology_id": "dress", "topology_version": "1", "source_vertex_count": 3},
                "Body": {"topology_id": "hm08", "topology_version": "8", "source_vertex_count": 20},
            }
            with self.assertRaisesRegex(GlbContractError, "also referenced by a non-source"):
                inject_per_mesh(path, path, metadata)

    def test_injects_extras_and_roundtrips(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p)
            self.assertEqual(inject(p, p, "hm08", "1.0", 3), 1)
            raw = p.read_bytes()
            size, kind = struct.unpack_from("<II", raw, 12)
            self.assertEqual(kind, JSON_CHUNK)
            doc = json.loads(raw[20:20 + size])
            expected = {"uvwSourceTopology": "hm08", "uvwSourceTopologyVersion": "1.0",
                        "uvwSourceVertexCount": 3}
            self.assertEqual(doc["asset"]["extras"], expected)
            self.assertEqual(doc["meshes"][0]["extras"], expected)
            self.assertEqual(doc["meshes"][0]["primitives"][0]["extras"], expected)

    def test_rejects_conflicting_existing_metadata(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p)
            inject(p, p, "hm08", "1.0", 3)
            with self.assertRaisesRegex(GlbContractError, "Conflicting uvwSourceTopology"):
                inject(p, p, "hm09", "1.0", 3)

    def test_unsigned_component_widths(self):
        for component in (5121, 5123, 5125):
            with self.subTest(component=component), tempfile.TemporaryDirectory() as d:
                p = Path(d) / "test.glb"
                fixture(p, component=component)
                self.assertEqual(inject(p, p, "hm08", "1.0", 3), 1)

    def test_converts_exact_blender_float_ids_to_uint32(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p, ids=(0, 1, 2, 0), component=5126)
            self.assertEqual(inject(p, p, "hm08", "1.0", 3), 1)
            doc, chunks = read_glb(p)
            binary = get_binary(doc, chunks)
            component, count, stride, start = resolve_source_accessor(doc, binary, 1)
            self.assertEqual(component, 5125)
            self.assertEqual(count, 4)
            values = [struct.unpack_from("<I", binary, start + i * stride)[0]
                      for i in range(count)]
            self.assertEqual(values, [0, 1, 2, 0])

    def test_rejects_fractional_blender_float_ids(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p, ids=(0.0, 1.5, 2.0, 0.0), component=5126)
            with self.assertRaisesRegex(GlbContractError, "exact in-range"):
                inject(p, p, "hm08", "1.0", 3)

    def test_rejects_nonfinite_blender_float_ids(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p, ids=(0.0, float("nan"), 2.0, 0.0), component=5126)
            with self.assertRaisesRegex(GlbContractError, "exact in-range"):
                inject(p, p, "hm08", "1.0", 3)

    def test_rejects_out_of_range_id(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p, ids=(0, 1, 3, 0))
            with self.assertRaisesRegex(GlbContractError, "outside"):
                inject(p, p, "hm08", "1.0", 3)

    def test_rejects_normalized(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p, normalized=True)
            with self.assertRaisesRegex(GlbContractError, "normalized"):
                inject(p, p, "hm08", "1.0", 3)

    def test_rejects_float_accessor(self):
        doc = {"meshes": [{"primitives": [{"attributes": {"POSITION": 0, "_UVW_SOURCE_VERTEX_ID": 1}}]}],
               "accessors": [{"count": 3}, {"bufferView": 0, "componentType": 5126,
               "count": 3, "type": "SCALAR"}],
               "bufferViews": [{"byteOffset": 0, "byteLength": 12}]}
        with self.assertRaises(GlbContractError):
            validate(doc, bytes(12), 3)

    def test_rejects_count_mismatch(self):
        doc = {"meshes": [{"primitives": [{"attributes": {"POSITION": 0, "_UVW_SOURCE_VERTEX_ID": 1}}]}],
               "accessors": [{"count": 3, "componentType": 5126, "type": "VEC3"}, {"bufferView": 0, "componentType": 5121,
               "count": 4, "type": "SCALAR"}],
               "bufferViews": [{"byteOffset": 0, "byteLength": 4}]}
        with self.assertRaisesRegex(GlbContractError, "count"):
            validate(doc, bytes(4), 3)


    def test_skin_contract_accepts_complete_skinned_mesh(self):
        doc = {
            "skins": [{"joints": [1], "inverseBindMatrices": 0}],
            "nodes": [{"mesh": 0, "skin": 0}, {"name": "root"}],
            "meshes": [{"primitives": [{"attributes": {
                "POSITION": 1, "JOINTS_0": 2, "WEIGHTS_0": 3
            }}]}],
            "bufferViews": [
                {"buffer": 0, "byteOffset": 0, "byteLength": 64},
                {"buffer": 0, "byteOffset": 64, "byteLength": 24},
                {"buffer": 0, "byteOffset": 88, "byteLength": 48},
            ],
            "accessors": [
                {"bufferView": 0, "componentType": 5126, "type": "MAT4", "count": 1},
                {"componentType": 5126, "type": "VEC3", "count": 3},
                {"bufferView": 1, "componentType": 5123, "type": "VEC4", "count": 3},
                {"bufferView": 2, "componentType": 5126, "type": "VEC4", "count": 3},
            ],
        }
        ibm_data = struct.pack("<16f", *([1.0, 0.0, 0.0, 0.0,
                                          0.0, 1.0, 0.0, 0.0,
                                          0.0, 0.0, 1.0, 0.0,
                                          0.0, 0.0, 0.0, 1.0]))
        joint_data = struct.pack("<12H", *([0] * 12))
        weight_data = struct.pack("<12f", *([1.0, 0.0, 0.0, 0.0] * 3))
        payload = ibm_data + joint_data + weight_data
        self.assertEqual(validate_skin_contract(doc, payload), 1)
        invalid_joint_data = struct.pack("<12H", *([1] + [0] * 11))
        with self.assertRaisesRegex(GlbContractError, "outside the skin"):
            validate_skin_contract(doc, ibm_data + invalid_joint_data + weight_data)
        invalid_weight_data = struct.pack("<12f", *([-0.1, 0.0, 0.0, 1.1] + [1.0, 0.0, 0.0, 0.0] * 2))
        with self.assertRaisesRegex(GlbContractError, "invalid weights"):
            validate_skin_contract(doc, ibm_data + joint_data + invalid_weight_data)
        underweighted_data = struct.pack("<12f", *([0.5, 0.0, 0.0, 0.0] * 3))
        with self.assertRaisesRegex(GlbContractError, "do not normalize to 1"):
            validate_skin_contract(doc, ibm_data + joint_data + underweighted_data)
        invalid_ibm = struct.pack("<16f", *([float("nan")] + [0.0] * 15))
        with self.assertRaisesRegex(GlbContractError, "inverseBindMatrices matrix 0"):
            validate_skin_contract(doc, invalid_ibm + joint_data + weight_data)

    def test_skin_contract_rejects_missing_skin(self):
        doc = {"nodes": [{"mesh": 0}], "meshes": [{"primitives": []}]}
        with self.assertRaisesRegex(GlbContractError, "no glTF skins"):
            validate_skin_contract(doc, b"")

    def test_skin_contract_rejects_missing_joint_weights(self):
        doc = {
            "skins": [{"joints": [1], "inverseBindMatrices": 0}],
            "nodes": [{"mesh": 0, "skin": 0}, {"name": "root"}],
            "meshes": [{"primitives": [{"attributes": {"POSITION": 1, "JOINTS_0": 2}}]}],
            "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": 64}],
            "accessors": [
                {"bufferView": 0, "componentType": 5126, "type": "MAT4", "count": 1},
                {"componentType": 5126, "type": "VEC3", "count": 3},
                {"componentType": 5123, "type": "VEC4", "count": 3},
            ],
        }
        ibm_data = struct.pack("<16f", *([1.0, 0.0, 0.0, 0.0,
                                          0.0, 1.0, 0.0, 0.0,
                                          0.0, 0.0, 1.0, 0.0,
                                          0.0, 0.0, 0.0, 1.0]))
        with self.assertRaisesRegex(GlbContractError, "JOINTS_0/WEIGHTS_0"):
            validate_skin_contract(doc, ibm_data)

    def test_rejects_float_source_accessor_sharing_buffer_view(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "shared.glb"
            fixture(p, ids=(0, 1, 2, 0), component=5126, shared_attribute=True)
            with self.assertRaisesRegex(GlbContractError, "bufferView is shared"):
                inject(p, p, "hm08", "1.0", 4)

    def test_integer_accessor_supports_topology_above_float_exact_range(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "integer_ids.glb"
            fixture(p, ids=(0, 1, 2, 0), component=5125)
            self.assertEqual(inject(p, p, "hm08", "1.0", 0x1000001), 1)

    def test_rejects_source_count_above_uint32_capacity(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "integer_ids.glb"
            fixture(p, ids=(0, 1, 2, 0), component=5125)
            with self.assertRaisesRegex(GlbContractError, "UINT32 source-ID capacity"):
                inject(p, p, "hm08", "1.0", 0x100000001)

    def test_rejects_float_topology_above_exact_integer_range(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "test.glb"
            fixture(p, ids=(0, 1, 2, 0), component=5126)
            with self.assertRaisesRegex(GlbContractError, r"below 2\^24"):
                inject(p, p, "hm08", "1.0", 0x1000001)



class MorphContractTests(unittest.TestCase):
    def fixture_doc(self):
        binary=struct.pack("<18f",*([0.0]*18))
        doc={"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"}],
             "bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36}],
             "meshes":[{"extras":{"targetNames":["body.height"],"uvwMorphTargets":[{"name":"body.height","morphId":"body.height","category":"Body","defaultWeight":0.0,"minWeight":0.0,"maxWeight":1.0,"expressionTags":[]}]},
                        "primitives":[{"attributes":{"POSITION":0},"targets":[{"POSITION":1}]}]}]}
        return doc,binary
    def test_valid_morph(self):
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc(); self.assertEqual(validate_morph_contract(doc,binary),1)
    def test_metadata_count_mismatch(self):
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc(); doc["meshes"][0]["extras"]["uvwMorphTargets"]=[]
        with self.assertRaisesRegex(GlbContractError,"count mismatch"): validate_morph_contract(doc,binary)
    def test_invalid_category(self):
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc(); doc["meshes"][0]["extras"]["uvwMorphTargets"][0]["category"]="Alien"
        with self.assertRaisesRegex(GlbContractError,"Unsupported morph category"): validate_morph_contract(doc,binary)
    def test_invalid_weight_range(self):
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc(); doc["meshes"][0]["extras"]["uvwMorphTargets"][0]["minWeight"]=1.5
        with self.assertRaisesRegex(GlbContractError,"invalid weight range"): validate_morph_contract(doc,binary)
    def test_target_names_must_match_metadata_order(self):
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc()
        doc["meshes"][0]["extras"]["targetNames"]=["body.width"]
        with self.assertRaisesRegex(GlbContractError,"does not match targetNames order"):
            validate_morph_contract(doc,binary)
    def test_nonfinite_delta(self):
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc(); bad=bytearray(binary); struct.pack_into("<f",bad,36,float("nan"))
        with self.assertRaisesRegex(GlbContractError,"non-finite"): validate_morph_contract(doc,bad)
    def test_same_slider_id_can_span_distinct_meshes(self):
        from copy import deepcopy
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc()
        doc["meshes"].append(deepcopy(doc["meshes"][0]))
        self.assertEqual(validate_morph_contract(doc,binary),2)

    def test_conflicting_shared_slider_metadata_is_rejected(self):
        from copy import deepcopy
        from uvw_glb_metadata import validate_morph_contract
        doc,binary=self.fixture_doc()
        duplicate=deepcopy(doc["meshes"][0])
        duplicate["extras"]["uvwMorphTargets"][0]["maxWeight"]=2.0
        doc["meshes"].append(duplicate)
        with self.assertRaisesRegex(GlbContractError,"identical cross-mesh semantics"):
            validate_morph_contract(doc,binary)

if __name__ == "__main__":
    unittest.main()
